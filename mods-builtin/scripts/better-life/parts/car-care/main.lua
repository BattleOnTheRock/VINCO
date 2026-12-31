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
--              on 2026-12-24 a set 0.9 read 0.5, 0.85 read 0.25, and 0.8 or less was a dead engine (S.engine in stage.lua)
--   tyres      distance and hard braking. Worn tyres lose grip in the rain, bald ones always: VEHICLE::
--              _0x119635536CC86D8E (SET_VEHICLE_REDUCE_GRIP, "model-verified, medium")
--   indicators VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS (vehicle, side, on): side 1 is left, 0 is right, one side at a
--              time (tested on build 1.0.2.1), hazard lights: road.lua. Others hear of it: "indicators"
--              {side}, without a side when it goes off
--   fetch.lua  an empty tank away from a station: fetch a can on foot, wait for the service, or ask somebody
--   owned.lua  the state of a car you bought ("car_owned" of Market apps), and what a storm does to it
--   road.lua   worn brakes, hazard lights, breakdowns and cold starts, each with a switch of its own
--   service    a bill to the Economy part (event "bill"), without it vh.cash_take
--   stations   the fuel stations of Map markers (events "place_find" / "place_found", kind "gas")
--   others     a pump, a charging point or a car wash of another part (Shops and counters): "car_ask" -> "car_state" how the car stands,
--              "car_fill" and "car_clean" put something right, whoever sends them has been paid. "pump_here": they serve this pump, so
--              our own prompt stays away
-- In testing: the engine left running when you get out (ped script flag 72, LeaveEngineOnWhenExitingVehicles, from
-- the game's own list of flags).

local ID = "car-care"
local page = vh.page("Car care")
local function n(name, ...) return vh.native(name, ...) end
local DIRT_READ = "VEHICLE::_0x08DEC77710F86AAA"
local TANK, MISFIRE, GRIP, TYRE_BURST, ENGINE_DAMAGE = "_UNNAMED::_0x27AF2B2CB362AC7B", "VEHICLE::_0xBC58A442E1F84703", "VEHICLE::_0x119635536CC86D8E", "VEHICLE::_0xF6EEA69D3C3FC26A", "_UNNAMED::_0xC26C7E69CF94CBB1"
local FLAG_ENGINE = 72
local CAN, CAN_SHARE, WASH, SERVICE, FULL = 60, 0.5, 25, 250, 90
local AGAIN = 5000                               -- ms in which the same car is not washed or serviced a second time

local cfg = vh.store.get("cfg", {})
local function def(k, v) if cfg[k] == nil then cfg[k] = v end end
def("fuel", true); def("dirt", true); def("wear", true); def("bar", true); def("tank", 45); def("life", 150); def("tell", true)
def("engine", false); def("gametank", true); def("tyres", true); def("tyrelife", 120)
def("onfoot", true); def("owned", true); def("storm", true)
def("badbrakes", false); def("breakdown", false); def("cold", false)
def("upright", true)
def("parts", true); def("person", true); def("plate", false)
def("prices", 100)
if cfg.indicators == nil or cfg.indicators2 == nil then cfg.indicators, cfg.indicators2 = true, true end   -- on since the game's answer is known
local function save() vh.store.set("cfg", cfg) end
-- Everything this part sells, at the price level you set (PAGE > Prices, 100 % from the start): what it costs now, in whole dollars.
local function priced(sum) return math.max(1, math.floor(sum * (tonumber(cfg.prices) or 100) / 100 + 0.5)) end
local cars = vh.store.get("cars", {})            -- model key as text -> {fuel, dirt, wear, km, t}
local function clamp(v, a, b) return v < a and a or v > b and b or v end
local function me() local p = n("PLAYER::PLAYER_PED_ID"); return p and p ~= 0 and p or nil end
local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function say(text) if cfg.tell then vh.notify("Car care: " .. text) end end
local told = {}
local function once(key, text) if not told[key] then told[key] = true; vh.log("car-care: " .. text) end end

local cur                                        -- {car, key, rec, speed}: the car you drive now
local road                                       -- road.lua: brakes, hazard lights, breakdowns, cold starts
local life                                       -- life.lua: history, single parts, workshops, the mechanic
local upright                                    -- upright.lua: a car on its roof or its side
local stuck, engineSet, meterOn = nil, false, false
local economyAt, econ = -99999, nil
vh.on("economy", function(_, v) economyAt, econ = vh.ticks(), type(v) == "table" and v or nil end)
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
local pumpAt = -99999                            -- somebody else serves the pump you stand at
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
local empties = {}                                -- every car that ran empty and stands blocked; stuck is the last of them
local function startable(car)                     -- "off, and it does not start by itself" lasts as long as the car: whoever filled it could not start it
  n("VEHICLE::SET_VEHICLE_UNDRIVEABLE", car, false)
  n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, false, true, false)
end
local function drivable(ours)                     -- ours: fuel is no longer counted, the game's tank must not stay empty
  if stuck and n("ENTITY::DOES_ENTITY_EXIST", stuck) then
    startable(stuck)
    if ours then tank(stuck, 1, "given back") end
    vh.log("car-care: the car can be driven again")
  end
  if stuck then empties[tostring(stuck)] = nil end
  stuck = nil
  for id, car in pairs(empties) do                -- an earlier car that ran empty: free as soon as it is filled, or when nothing counts any more
    local there = n("ENTITY::DOES_ENTITY_EXIST", car)
    if ours or not there or cur and cur.id == id and cur.rec.fuel > 0 then
      if there then startable(car) end
      if there and ours then tank(car, 1, "given back") end
      empties[id] = nil
    end
  end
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
  if vh.ticks() - (cur.washed or -1e9) < AGAIN then return vh.notify("Car care: it has just been washed") end      -- a key that bounces paid three washes (keep.lua, 2026-12-26)
  local sum = priced(WASH)
  if not pay(sum, "a car wash") then return end
  cur.washed = vh.ticks()
  cur.rec.dirt = 0
  n("VEHICLE::SET_VEHICLE_DIRT_LEVEL", cur.car, 0.0)
  keep()
  vh.notify("Car care: washed ($" .. sum .. ")")
end
local function serviced(c)                        -- c: the car you drive, or the one the mechanic stands at
  if not c then return vh.notify("Car care: sit at the wheel first") end
  if (n("ENTITY::GET_ENTITY_SPEED", c.car) or 0) >= 1 then return vh.notify("Car care: stop the car first") end
  if vh.ticks() - (c.served or -1e9) < AGAIN then return vh.notify("Car care: the roadside service has just been here") end
  local sum = priced(SERVICE)
  if not pay(sum, "the roadside service") then return end
  c.served = vh.ticks()
  c.rec.fuel, c.rec.wear, c.rec.tyres = 1, 0, 0
  road.fixed(c.car)
  life.served(c, "service")
  life.fixed(c.key, {"tyres"}, sum)
  n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", c.car, 1.0)
  for wheel = 0, 5 do pcall(n, "VEHICLE::SET_VEHICLE_TYRE_FIXED", c.car, wheel) end
  tank(c.car, 1, "service")
  drivable()
  undo(c.car)                                     -- misfire, speed and grip are put right
  keep(); meter()
  vh.log("car-care: roadside service, fuel full, engine and tyres new, engine health 1.0")
  vh.notify("Car care: the roadside service filled the tank, serviced the engine and fitted new tyres ($" .. sum .. ")")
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
local fetch                                      -- fetch.lua: the way to a can when there is no station here
local function fillUp()
  if fetch.running() then return fetch.ask() end      -- once more: never mind
  local s, d = nearest()
  if s and d <= 30 then return refuel(1, priced(FULL) * (1 - (cur and cur.rec.fuel or 0)), "filling up at " .. s.name) end
  if still() and cur.rec.fuel < 0.98 and fetch.ask() then return end
  refuel(CAN_SHARE, priced(CAN), "a can of fuel")
end
local function pour(car, key, share)              -- from a can you carried
  local r = cars[key]
  if not r then return end
  r.fuel = clamp(r.fuel + share, 0, 1)
  tank(car, r.fuel, "a can")
  drivable()
  if cur then cur.tankSet = nil end
  keep(); meter()
  vh.notify(string.format("Car care: poured in, the tank is at %d %%", math.floor(r.fuel * 100 + 0.5)))
end
local function poured(key, share)                 -- a can that was in your hand when the fetching ended: into the car's record, and the game is not touched
  local r = cars[key]
  if not r then return end
  r.fuel = clamp(r.fuel + share, 0, 1)
  keep()
  vh.log(string.format("car-care: the can in your hand counts as poured in, the tank is at %d %%", math.floor(r.fuel * 100 + 0.5)))
end
local W = load(vh.read_file("window.lua"), "=window")()(vh)      -- the workshop and the car on its roof ask with a window
fetch = load(vh.read_file("fetch.lua"), "=fetch")()(vh, {n = n, cfg = cfg, me = me, pos = pos, cur = function() return cur end, nearest = nearest, stations = function() return stations end, pay = pay, pour = pour, poured = poured,
  service = function() service() end, can = function() refuel(CAN_SHARE, priced(CAN), "a can of fuel") end, fuel = function(key) return cfg.fuel and cars[key] and cars[key].fuel or 1 end,
  CAN = CAN, SHARE = CAN_SHARE, SERVICE = SERVICE, price = priced, log = function(text) vh.log("car-care: " .. text) end})

-- ---------------------------------------------------------------------------------------------------- indicators (in testing)
local blink = {side = nil, at = 0, from = 0, turned = false, steady = 0}
local function indicate(side)                     -- "left", "right", nil: off. The game shows one side at a time
  if not cur then return end
  local car = cur.car
  local hazards = side and road.blinking()
  if hazards then road.hazard(false) end
  if blink.side == side then side = nil end
  if blink.side then n("VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS", car, blink.side == "left", false) end
  if side then n("VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS", car, side == "left", true) end
  once("blink", "indicator " .. tostring(side) .. " (VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS, side 1 = left, 0 = right)")
  vh.emit("indicators", {from = ID, side = side})
  blink = {side = side, at = vh.ticks(), from = math.deg(n("ENTITY::GET_ENTITY_HEADING", car) or 0), turned = false, steady = 0}
  if side and hazards then                        -- the menu puts both indicators out for 0.6 s after hazard lights: light it once more after that
    local mine = blink
    vh.after(700, function() if blink == mine and cur and cur.car == car then n("VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS", car, side == "left", true) end end)
  end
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
local parked                                     -- {car, key, model, out}: the one you got out of last; out: under the open sky
local function parkedCar() return parked end
local nextTick, lastTick, nextApply, nextRoad, nextSave, offRoad, wearStage = 0, 0, 0, 0, 0, false, 0
life = load(vh.read_file("life.lua"), "=life")()(vh, {W = W, n = n, cfg = cfg, cars = cars, SERVICE = SERVICE, price = priced, me = me, pos = pos, say = say, cur = function() return cur end, still = still, pay = pay, keep = keep,
  undo = undo, drivable = drivable, fixed = function(car) road.fixed(car) end, start = function(c) return road.start(c) end})
road = load(vh.read_file("road.lua"), "=road")()(vh, {n = n, cfg = cfg, me = me, pos = pos, say = say, cur = function() return cur end, keep = keep, once = once, GRIP = GRIP,
  rain = function() return tonumber(n("MISC::GET_RAIN_LEVEL")) or 0 end, lying = function() return upright.offered() end})
local owned = load(vh.read_file("owned.lua"), "=owned")()(vh, {n = n, cfg = cfg, record = record, cars = cars, keep = keep, pay = pay, price = priced, tell = function(...) life.tell(...) end, note = function(...) life.note(...) end,
  economy = function() return vh.ticks() - economyAt < 10000 and econ or nil end, hex = function(key) return string.format("%X", math.tointeger(tonumber(tostring(key):match("^[^/]+"))) or 0) end,
  parked = function() return not cur and parkedCar() or nil end, outside = function(c) return c.out ~= false end,
  again = function(key)                           -- a value was written from outside: the car you sit in shows it at once
    if not cur or cur.key ~= key then return end
    cur.tankSet, cur.dirtSet = nil, nil
    if cur.rec.fuel > 0 and (stuck or empties[cur.id]) then drivable() end
    nextApply = 0
  end})
local function hazard()
  if not road.blinking() and not cur then return vh.notify("Car care: sit at the wheel first") end
  if blink.side then indicate(blink.side) end
  road.hazard(not road.blinking())
end
local pump, pumpPrice                            -- the prompt at a fuel station
upright = load(vh.read_file("upright.lua"), "=upright")()(vh, {W = W, n = n, cfg = cfg, me = me, pos = pos, parked = function() return parked end, pay = pay, price = priced,
  helper = function(done, o) return life.helper(done, o) end, helping = function() return life.helping() end,
  free = load(vh.read_file("free.lua"), "=free")()(vh, {me = me, pos = pos,
    there = function(e) return e ~= nil and e ~= 0 and n("ENTITY::DOES_ENTITY_EXIST", e) == true end,
    far = function(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end,
    car = function(e) local v = n("PED::GET_VEHICLE_PED_IS_USING", e, false) return v and v ~= 0 and v or nil end})})
local function leave()
  if cur then parked = {car = cur.car, key = cur.key, model = cur.model, out = (call("INTERIOR::GET_INTERIOR_FROM_ENTITY", cur.car) or 0) == 0} end
  fetch.empty(false)
  if pump then vh.note_close(pump) end
  pump, pumpPrice = nil, nil
  if cur and blink.side and n("ENTITY::DOES_ENTITY_EXIST", cur.car) then indicate(blink.side) end    -- off: nobody watches it any more
  if cur then
    undo(cur.car); keep()
    if n("ENTITY::DOES_ENTITY_EXIST", cur.car) then life.plate(cur.car, "get out") end
    life.tell(cur.key, cur.rec, cur.model)
  end
  life.leave()
  road.leave()
  if blink.side then vh.emit("indicators", {from = ID}) end      -- the car is gone, and its light with it
  cur, atStation, wearStage = nil, nil, 0
  blink.side = nil
  meter()
end
local modeAt = -1e9                               -- a mode with rules of its own runs (Outbreak), said every three seconds: your car is as you left it
vh.on("mode_on", function(_, v) if type(v) == "table" then modeAt = v.on == true and vh.ticks() or -1e9 end end)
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
  if not car or now - modeAt < 10000 or n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) ~= ped or n("ENTITY::IS_ENTITY_DEAD", ped) then
    if cur then leave() end
    return
  end
  local key = life.key(car)
  if not cur or cur.key ~= key or cur.id ~= tostring(car) then       -- another car, also one of the same model
    if cur then leave() end
    parked = nil
    cur = {car = car, key = key, id = tostring(car), rec = record(key), speed = 0, model = tostring(vh.model_name(vh.model_key(car)) or "")}
    life.plate(car, "get in"); life.start(cur)
    if cfg.indicators then vh.emit("indicators", {from = ID}) end      -- nothing blinks yet: Traffic rules knows now that it can hear of it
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

  if cfg.fuel and vh.has("mission") and vh.mission() == true then      -- a mission never waits for a car: nothing is counted, and an empty one drives
    if rec.fuel <= 0 and cur.free ~= true then
      cur.free = true
      drivable(true)
      if not stuck then tank(car, 1, "a mission runs") startable(car) end
    end
    fetch.empty(false)
  elseif cfg.fuel then
    if cur.free then cur.free = nil if rec.fuel <= 0 then tank(car, 0, "the mission is over") end end
    if rec.fuel > 0 then
      local before = rec.fuel
      rec.fuel = math.max(0, rec.fuel - (0.3 + 0.7 * math.min(1.6, speed / 40) ^ 1.5) / (cfg.tank * 60) * dt)
      if before >= 0.15 and rec.fuel < 0.15 then say("fuel is low") end
      if rec.fuel <= 0 then
        n("VEHICLE::SET_VEHICLE_UNDRIVEABLE", car, true)
        stuck = car
        empties[tostring(car)] = car
        tank(car, 0, "empty")
        vh.log("car-care: out of fuel (the game's tank at 0, VEHICLE::SET_VEHICLE_ENGINE_ON off, SET_VEHICLE_UNDRIVEABLE)")
        vh.note{kind = "error", title = "Car care", text = "Out of fuel. Use a can or call the roadside service (the part's page, or their keys)"}
      end
    end
    if rec.fuel <= 0 then n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, false, true, true) end
    fetch.empty(rec.fuel <= 0 and speed < 1 and (not vh.has("mission") or vh.mission() == false) and nearest() ~= nil and select(2, nearest()) > 30)
  elseif stuck then drivable(true) end

  life.hold(cur, now)
  if cfg.dirt then
    if now >= nextRoad then
      nextRoad = now + 2000
      local p = pos(car)
      local road = speed > 3 and vh.has("road_near") and vh.road_near(p) or nil
      offRoad = speed > 3 and vh.has("road_near") and (not road or math.sqrt((road.x - p.x) ^ 2 + (road.y - p.y) ^ 2) > 15) or false
    end
    local waxed = (rec.wax or 0) > 0 and 0.5 or 1
    rec.wax = waxed < 1 and math.max(0, rec.wax - km) or nil
    rec.dirt = clamp(rec.dirt + km / 40 * (rain > 0.1 and 3 or 1) * owned.dirt() * (offRoad and 4 or 1) * waxed, 0, 1)
    if speed < 1 and rain > 0.5 and rec.dirt > 0.3 then rec.dirt = math.max(0.3, rec.dirt - dt / 120) end
  end

  if cfg.wear then
    rec.wear = clamp(rec.wear + km / cfg.life * (speed > 38 and 2 or 1) * life.oil(rec), 0, 1)
    if cfg.tyres then
      rec.tyres = clamp(rec.tyres + km / cfg.tyrelife * life.tyre(rec) + (cur.speed - speed > 4 and cur.speed - speed <= 10 and 0.0015 or 0), 0, 1)   -- hard braking
    end
    life.drive(cur, km, cur.speed - speed, speed)
    road.drive(cur, km, speed)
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
  local price = cfg.fuel and here and speed < 3 and rec.fuel < 0.9 and now - pumpAt >= 10000 and math.floor(priced(FULL) * (1 - rec.fuel) + 0.5) or nil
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
  if now >= nextTick then nextTick = now + 500; tick(now); upright.watch(now); fetch.tick() end
  road.frame(now)
end)
vh.on("player_spawned", function() engineSet = false; leave(); parked = nil; upright.stop(); life.stop(); road.stop(); fetch.stop(); owned.stop() end)

-- ---------------------------------------------------------------------------------------------------- for pumps and washes of other parts
local function tellCar()
  local c = cur or parked
  if c and not cur and not n("ENTITY::DOES_ENTITY_EXIST", c.car) then parked, c = nil, nil end
  local ped, r = me(), c and cars[c.key]
  if not r then return vh.emit("car_state", {from = ID, wheel = false, fuels = cfg.fuel, dirts = cfg.dirt}) end
  local a, b = pos(c.car), ped and pos(ped)
  vh.emit("car_state", {from = ID, key = c.key, model = c.model, wheel = cur ~= nil, still = (n("ENTITY::GET_ENTITY_SPEED", c.car) or 0) < 1,
    far = a and b and math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) or 0, fuel = r.fuel, dirt = r.dirt, wax = r.wax or 0, fuels = cfg.fuel, dirts = cfg.dirt})
end
local function theirs(v)                          -- the car such an event is about: yours, or the one you just got out of
  local c = type(v) == "table" and (cur or parked) or nil
  return c and v.key == c.key and n("ENTITY::DOES_ENTITY_EXIST", c.car) and c or nil, c and cars[c.key]
end
vh.on("car_ask", function() tellCar() end)
-- A garage had it in the meantime (the tow service of City services): engine and tyres are as new, and so is what stands written down here.
vh.on("car_mended", function(_, v)
  if type(v) ~= "table" or v.key == nil then return end
  local c = cur or parked
  local here = c and tostring(c.car) == tostring(v.car) and c or nil
  local key = here and here.key or tostring(v.key)
  local r = cars[key]
  if not r then return end
  r.wear, r.tyres = 0, 0
  if here then here.rec = r life.served(here, "service") road.fixed(here.car) undo(here.car) end
  life.fixed(key, {"tyres"}, 0)
  keep()
  vh.log("car-care: mended in a garage: engine and tyres new")
end)
vh.on("pump_here", function(_, v) pumpAt = type(v) == "table" and v.on == true and vh.ticks() or -99999 end)
vh.on("car_fill", function(_, v)
  local c, r = theirs(v)
  local share = c and tonumber(v.share)
  if not share or not cfg.fuel or share <= 0 then return end
  local before = r.fuel
  r.fuel = clamp(r.fuel + share, 0, 1)
  if math.floor(r.fuel * 20) ~= math.floor(before * 20) or before <= 0 or r.fuel >= 1 or v.last then tank(c.car, r.fuel, "filled by another part") end
  if stuck and tostring(stuck) == tostring(c.car) or empties[tostring(c.car)] then drivable() end
  if v.last then keep(); meter(); vh.log(string.format("car-care: filled by %s to %.2f", tostring(v.from), r.fuel)) end
end)
vh.on("car_clean", function(_, v)
  local c, r = theirs(v)
  if not c or not cfg.dirt then return end
  r.dirt = math.min(r.dirt, clamp(tonumber(v.to) or 0, 0, 1))
  local wax = clamp(tonumber(v.wax) or 0, 0, 500)
  if wax > 0 then r.wax = wax end                 -- kilometres it takes dirt only half as fast
  n("VEHICLE::SET_VEHICLE_DIRT_LEVEL", c.car, r.dirt + 0.0)
  if cur then cur.dirtSet = r.dirt end
  keep()
  vh.log(string.format("car-care: washed by %s to %.2f, wax for %.0f km", tostring(v.from), r.dirt, wax))
end)
vh.on_stop(function()
  local ped = me()
  drivable(true)
  if ped and engineSet then n("PED::SET_PED_CONFIG_FLAG", ped, FLAG_ENGINE, false) end
  engineSet = false
  leave()
  upright.stop()
  life.stop()
  road.stop()
  fetch.stop()
end)

-- ---------------------------------------------------------------------------------------------------- page
local build
local function set(k, v)
  cfg[k] = v
  if not v and cur and k == "wear" then undo(cur.car) end                 -- the engine runs as before
  if not v and cur and k == "indicators" and blink.side then indicate(blink.side) end
  if not v and k == "indicators" then vh.emit("indicators", {from = ID, off = true}) end
  if not v and k == "upright" then upright.stop() end
  if not v and (k == "onfoot" or k == "fuel") then fetch.stop() end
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
  page:status("On the road", function() return road.text() end)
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
  page:help("At a fuel station: a full tank for up to $" .. priced(FULL) .. ". Anywhere else you choose: fetch a can on foot, half a tank for $" .. priced(CAN) .. ", wait for the roadside service, or ask somebody. The same once more: never mind.")
  page:status("Storm damage", function() local s = owned.damage() return s and "$" .. s.sum .. " to mend" or "none" end)
  page:action("Have the storm damage mended", function() owned.mend() end)
  page:action("Lead me to the nearest fuel station", function()
    local s, _, p = nearest()
    if not s then return vh.notify("Car care: no fuel station known. Switch the Map markers part on and sit at a wheel") end
    vh.emit("guide_to", {name = s.name, x = s.x, y = s.y, z = p.z, from = ID})
  end)
  page:action("Wash the car ($" .. priced(WASH) .. ")", wash)
  page:action("Roadside service ($" .. priced(SERVICE) .. ")", service)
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
  page:help("Old oil wears the engine faster, a flat battery takes a moment to start. Worn brakes count for what the car is worth; how they brake has a switch of its own below.")
  page:toggle("Say what happens", cfg.tell, function(v) set("tell", v) end)
  page:slider("Prices", 25, 300, 25, cfg.prices, function(v) cfg.prices = v; save(); vh.after(0, build) end, "%")
  page:help("In testing. Everything this part sells follows: at 100 % a wash is $25, the roadside service $250, a can of fuel $60 and a full tank up to $90.")
  page:section("Keys")
  page:key("fill", "Fill up, or use a can", nil, fillUp)
  page:key("service", "Roadside service", nil, service)
  page:section("Indicators")
  page:toggle("Indicators", cfg.indicators, function(v) set("indicators", v) end)
  page:help("Give the two keys below a key of your choice. An indicator goes off by itself after the turn, or after 30 seconds. A car without hazard lights of its own lets the two sides take turns.")
  page:key("left", "Indicator left", nil, function() if cfg.indicators then indicate("left") end end)
  page:key("right", "Indicator right", nil, function() if cfg.indicators then indicate("right") end end)
  page:key("hazard", "Hazard lights", nil, hazard)
  page:action("Hazard lights on or off", hazard)
  page:help("They stay on when you get out.")
  page:section("In testing")
  page:toggle("Fetch fuel on foot", cfg.onfoot, function(v) set("onfoot", v) end)
  page:help("In testing. An empty tank away from a station: walk there and carry a can back. Needs the Map markers part. Off: a can is always at hand, at the wheel, as before.")
  page:toggle("A car you buy is as it was sold", cfg.owned, function(v) set("owned", v) end)
  page:help("In testing. Market apps tells what state it is in, how worn, and how much fuel is left. Off: a guess.")
  page:toggle("Storms leave their mark", cfg.storm, function(v) set("storm", v) end)
  page:help("In testing. More dirt, and in a hurricane something can fall on a car you left outside. The insurance pays all but $50, without one you decide.")
  page:toggle("Help with a car on its roof or side", cfg.upright, function(v) set("upright", v) end)
  page:help("In testing. Stand beside the car you drove last when it lies still: push it back on its wheels, if there is room for it, or have the roadside service do it for $100, $250 for something heavy. Not in a mission, in water or with the police after you.")
  page:toggle("Worn brakes brake worse", cfg.badbrakes, function(v) set("badbrakes", v) end)
  page:help("Not seen in the game yet, so it is off. While you brake hard the tyres hold less: from 70 % at high speed, from 90 % always. New pads put it right.")
  page:toggle("Breakdowns at the roadside", cfg.breakdown, function(v) set("breakdown", v) end)
  page:help("Not seen in the game yet, so it is off. An engine worn to 90 % may give up on the way, once in fifteen minutes at most. Never in a mission or with the police after you. Look under the bonnet, or call the roadside service.")
  page:toggle("Cold starts with a weak battery", cfg.cold, function(v) set("cold", v) end)
  page:help("Not seen in the game yet, so it is off. From 80 % worn the engine turns over a few times first, longer at night and in the rain.")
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
  local lying = upright.down()
  vh.emit("contacts", {from = ID, list = {{id = "service", name = "Roadside service", sub = "Fuel, engine and tyres, wherever you stand", acts = {
    {act = "service", text = "Send somebody", right = "$" .. priced(SERVICE), confirm = "Call the roadside service for $" .. priced(SERVICE) .. "?", why = not cur and "Sit at the wheel first" or not still_ and "Stop the car first" or nil},
    {act = "station", text = "Where is the next fuel station?", why = not nearest() and "Sit at the wheel first" or nil},
    {act = "shop", text = "Where is the next workshop?", why = not life.nearest() and "Sit at the wheel first" or nil},
    {act = "upright", text = "My car lies on its roof or side", why = not lying and "Not the car you drove last, or not now" or nil}}}}})
end)
vh.on("contact_call", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  if v.act == "service" then service() elseif v.act == "upright" then upright.service((upright.down())) elseif v.act == "station" or v.act == "shop" then
    local s, d, p = (v.act == "shop" and life.nearest or nearest)()
    if not s then return end
    vh.emit("guide_to", {name = s.name, x = s.x, y = s.y, z = p.z, from = ID})
    local imperial = vh.has("units") and vh.units() == "imperial"
    vh.notify(string.format(imperial and "Car care: %s, %.1f mi" or "Car care: %s, %.1f km", s.name, d / (imperial and 1609 or 1000)))
  end
end)

vh.on("probe_brakes", function(_, e)      -- Game probe measures the braking distance with new and with worn pads
  if not cur or type(e) ~= "table" or type(e.worn) ~= "number" then return end
  local was = cur.rec.brakes
  cur.rec.brakes = math.max(0, math.min(1, e.worn))
  vh.emit("probe_brakes_set", {was = was, worn = cur.rec.brakes})
end)
