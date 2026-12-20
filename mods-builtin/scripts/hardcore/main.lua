-- Hardcore: the realism and difficulty wishes of the community in one mod (the GTA VI mod wish lists of 2026, above all
-- the GTAForums thread on hardcore realism). Every part has its own switch; the levels Realistic and Hardcore set them
-- all at once, Custom keeps your own choice. Off puts the game's values back.
--   slow or no health regeneration         SET_PLAYER_HEALTH_RECHARGE_MULTIPLIER (corroborated)
--   more damage taken                      the health you lose is multiplied in Lua (no native guessed)
--   limp when badly hurt                   SET_PED_MOVE_RATE_OVERRIDE (corroborated)
--   short breath under water               SET_PED_MAX_TIME_UNDERWATER (corroborated)
--   deadly headshots (people around you)   _SET_PED_HEADSHOT_DAMAGE_MULTIPLIER (guide name, in testing)
--   shot cars stall instead of exploding   SET_DISABLE_VEHICLE_PETROL_TANK_FIRES / _DAMAGE, SET_FORCE_VEHICLE_
--                                          ENGINE_DAMAGE_BY_BULLET (corroborated)
--   hospital bill after dying              vh.cash_take after you are back (in testing)
--   seatbelt (Delete in a car)             config flag 32, "can fly through the windscreen" (number from GTA V,
--                                          in testing)
--   police remember your car               the car you were wanted in; seen in it again by police -> a star
--   speeding fines                         fast past police you can be seen by -> a fine or a star
-- Built-in mod of VINCO (MIT), off until you switch it on in MODS > Built-in. In testing.

local LEVELS = {"Off", "Realistic", "Hardcore", "Custom"}
local PRESET = {
  [2] = {regen = 2, damage = 2, limp = true, breath = 2, headshot = true, nofire = true, bill = 2, belt = true, apb = true, fines = true},
  [3] = {regen = 3, damage = 3, limp = true, breath = 3, headshot = true, nofire = true, bill = 3, belt = true, apb = true, fines = true},
}
local REGEN = {{"Normal", 1.0}, {"Slow", 0.25}, {"Off", 0.0}}
local DAMAGE = {{"Normal", 1.0}, {"x1.5", 1.5}, {"x2", 2.0}}
local BREATH = {{"Normal", nil}, {"20 s", 20.0}, {"10 s", 10.0}}
local BILL = {{"None", 0}, {"$500", 500}, {"$2,000", 2000}}
local cfg = vh.store.get("cfg", {level = 1, regen = 1, damage = 1, limp = false, breath = 1, headshot = false, nofire = false,
                                 bill = 1, belt = false, apb = false, fines = false})
local apb = vh.store.get("apb", nil)   -- {model, parts, until}
local belted, lastHealth, limping, died, beltKeyWas = false, nil, false, false, false
local touched = {}                     -- people and cars already set up: handle -> time
local copCache = {}                    -- model key -> true / false
local nextScan, nextLaw, lastFine, wantedCar = 0, 0, 0, nil

local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function player() return n("PLAYER::GET_PLAYER_INDEX") end
local function myCar() local p = me(); return p and n("PED::GET_VEHICLE_PED_IS_USING", p, false) end
local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function dist(a, b) local dx, dy, dz = a.x - b.x, a.y - b.y, a.z - b.z; return math.sqrt(dx * dx + dy * dy + dz * dz) end
local function on() return cfg.level ~= 1 end
local function save() vh.store.set("cfg", cfg) end
local function imperial() return vh.has("units") and vh.units() == "imperial" end

local function fingerprint(v)
  local parts = vh.vehicle_parts and vh.vehicle_parts(v) or {}
  table.sort(parts)
  return table.concat(parts, ",")
end
local function isCop(p)
  local key = vh.model_key(p)
  if copCache[key] == nil then
    local name = string.lower((vh.model_name(key)) or "")
    copCache[key] = name:find("police") ~= nil or name:find("copsc") ~= nil or name:find("mmcops") ~= nil or
      name:find("sheriff") ~= nil or name:find("trooper") ~= nil or name:find("swat") ~= nil or name:find("_cop_") ~= nil
  end
  return copCache[key]
end
local function copSees(radius)
  local p = me()
  for _, ped in ipairs(vh.nearby_people(radius, 24)) do
    if isCop(ped) and n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", ped, p, true, false) then return ped end
  end
end

-- ---------------------------------------------------------------------------------------------------- set / reset
local function applyPlayer()
  local p = me()
  if not p then return end
  n("PLAYER::SET_PLAYER_HEALTH_RECHARGE_MULTIPLIER", player(), on() and REGEN[cfg.regen][2] or 1.0)
  local breath = on() and BREATH[cfg.breath][2]
  if breath then n("PED::SET_PED_MAX_TIME_UNDERWATER", p, breath) end
  if not (on() and cfg.limp) and limping then n("PED::SET_PED_MOVE_RATE_OVERRIDE", p, 1.0); limping = false end
  if not (on() and cfg.belt) and belted then n("PED::SET_PED_CONFIG_FLAG", p, 32, true); belted = false end
end
local function reset()
  local p = me()
  n("PLAYER::SET_PLAYER_HEALTH_RECHARGE_MULTIPLIER", player(), 1.0)
  if p then
    n("PED::SET_PED_MAX_TIME_UNDERWATER", p, 30.0)  -- the game's usual breath
    n("PED::SET_PED_MOVE_RATE_OVERRIDE", p, 1.0)
    n("PED::SET_PED_CONFIG_FLAG", p, 32, true)
  end
  limping, belted, touched = false, false, {}
end
local function setLevel(i)
  cfg.level = i
  if PRESET[i] then for k, v in pairs(PRESET[i]) do cfg[k] = v end end
  save()
  if i == 1 then reset() else applyPlayer() end
  vh.notify("Hardcore: " .. LEVELS[i])
end

-- ---------------------------------------------------------------------------------------------------- each frame
vh.on_frame(function()
  if not on() then return end
  local p = me()
  if not p or n("ENTITY::IS_ENTITY_DEAD", p) then lastHealth = nil; return end
  local now = vh.ticks()
  local health = n("ENTITY::GET_ENTITY_HEALTH", p)
  local max = n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false)
  -- more damage: what was lost since the last frame, once more times (factor - 1)
  local factor = DAMAGE[cfg.damage][2]
  if lastHealth and health < lastHealth and factor > 1 then
    local extra = math.floor((lastHealth - health) * (factor - 1) + 0.5)
    health = math.max(0, health - extra)
    n("ENTITY::SET_ENTITY_HEALTH", p, health, nil, false, false)
  end
  lastHealth = health
  -- limp below 35 % of the health
  if cfg.limp and max > 0 then
    local hurt = health < max * 0.35
    if hurt ~= limping then n("PED::SET_PED_MOVE_RATE_OVERRIDE", p, hurt and 0.75 or 1.0); limping = hurt end
    if hurt then vh.draw_rect(0, 0, 1, 1, 0x60000018) end
  end
  -- the seatbelt: Delete in a car
  local car = myCar()
  if cfg.belt and car then
    local down = vh.key_down("DELETE")
    local hit = down and not beltKeyWas
    beltKeyWas = down
    if hit then
      belted = not belted
      n("PED::SET_PED_CONFIG_FLAG", p, 32, not belted)
      vh.notify(belted and "Seatbelt on" or "Seatbelt off")
    end
    if not belted then vh.draw_text("BELT", 0.965, 0.94, 0.018, 0xFF6B6BFF, 1) end
  elseif belted and not car then
    belted = false
    n("PED::SET_PED_CONFIG_FLAG", p, 32, true)
  end
  -- every 2 s: the people and cars around you
  if now >= nextScan then
    nextScan = now + 2000
    if cfg.headshot then
      for _, ped in ipairs(vh.nearby_people(60, 24)) do
        if not touched[ped] then n("PED::_SET_PED_HEADSHOT_DAMAGE_MULTIPLIER", ped, 10.0); touched[ped] = now end
      end
    end
    if cfg.nofire then
      local cars = vh.nearby_vehicles and vh.nearby_vehicles(60, 16) or {}
      if car then table.insert(cars, car) end
      for _, v in ipairs(cars) do
        if not touched[v] then
          n("VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_FIRES", v, true)
          n("VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_DAMAGE", v, true)
          n("VEHICLE::SET_FORCE_VEHICLE_ENGINE_DAMAGE_BY_BULLET", v, true)
          touched[v] = now
        end
      end
    end
    for h, t in pairs(touched) do if now - t > 300000 then touched[h] = nil end end  -- handles get reused
  end
  -- every second: the law
  if now >= nextLaw then
    nextLaw = now + 1000
    local wanted = n("PLAYER::GET_PLAYER_WANTED_LEVEL", p)
    if cfg.apb then
      if wanted > 0 and car then wantedCar = {model = vh.model_key(car), parts = fingerprint(car)} end
      if wanted == 0 and wantedCar then
        apb = {model = wantedCar.model, parts = wantedCar.parts, till = os.time() + 1800}
        vh.store.set("apb", apb)
        wantedCar = nil
        vh.notify("Hardcore: the police have your car's description for 30 minutes - change its parts or the car")
      end
      if apb and wanted == 0 and car and vh.model_key(car) == apb.model then
        if os.time() > apb.till then apb = nil; vh.store.set("apb", nil)
        elseif fingerprint(car) ~= apb.parts then apb = nil; vh.store.set("apb", nil); vh.notify("Hardcore: the car looks different now - the police lost it")
        elseif copSees(40) then
          n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", p, 1)
          vh.notify("Hardcore: a police officer recognised your car")
        end
      end
    end
    if cfg.fines and wanted == 0 and car and now - lastFine > 60000 then
      local speed = n("ENTITY::GET_ENTITY_SPEED", car)
      if speed > 33.5 and copSees(35) then   -- 33.5 m/s = 120 kph / 75 mph
        lastFine = now
        if math.random() < 0.5 then
          local ok = vh.cash_take(250)
          vh.notify(ok and (imperial() and "Speeding fine: $250 (over 75 mph)" or "Speeding fine: $250 (over 120 kph)") or "Speeding - the police want a word")
          if not ok then n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", p, 1) end
        else
          n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", p, 1)
          vh.notify("Speeding in front of the police")
        end
      end
    end
  end
end)

vh.on("player_died", function() died = true; belted = false; lastHealth = nil end)
vh.on("player_spawned", function()
  if not on() then return end
  applyPlayer()
  local bill = BILL[cfg.bill][2]
  if died and bill > 0 then
    vh.after(3000, function()
      local ok, why = vh.cash_take(bill)
      vh.notify(ok and string.format("Hospital bill: $%d", bill) or ("Hospital bill not paid: " .. tostring(why)))
    end)
  end
  died = false
end)
vh.after(1000, function() if on() then applyPlayer() end end)

-- ---------------------------------------------------------------------------------------------------- page
local page = vh.page("Hardcore")
local build
local function custom(k, v) cfg[k] = v; cfg.level = 4; save(); applyPlayer(); build() end
build = function()
  page:clear()
  page:choice("Level", LEVELS, cfg.level, function(i) setLevel(i); build() end)
  page:info("Realistic and Hardcore switch on every part below; changing one part makes it Custom.")
  page:section("Body")
  local names = function(t) local r = {}; for i, e in ipairs(t) do r[i] = e[1] end; return r end
  page:choice("Health regeneration", names(REGEN), cfg.regen, function(i) custom("regen", i) end)
  page:choice("Damage you take", names(DAMAGE), cfg.damage, function(i) custom("damage", i) end)
  page:toggle("Limp when badly hurt", cfg.limp, function(v) custom("limp", v) end)
  page:choice("Breath under water", names(BREATH), cfg.breath, function(i) custom("breath", i) end)
  page:choice("Hospital bill", names(BILL), cfg.bill, function(i) custom("bill", i) end)
  page:section("Weapons and cars")
  page:toggle("Headshots kill (people around you)", cfg.headshot, function(v) custom("headshot", v) end)
  page:toggle("Shot cars stall instead of exploding", cfg.nofire, function(v) custom("nofire", v) end)
  page:toggle("Seatbelt (Delete in a car)", cfg.belt, function(v) custom("belt", v) end)
  page:section("Police")
  page:toggle("Police remember your car", cfg.apb, function(v) custom("apb", v); if not v then apb = nil; vh.store.set("apb", nil) end end)
  page:toggle("Speeding fines", cfg.fines, function(v) custom("fines", v) end)
  page:action("Forget my car's description", function() apb = nil; wantedCar = nil; vh.store.set("apb", nil); vh.notify("Hardcore: description forgotten") end)
  page:info("Changing a part switches the level to Custom. People and cars are set up as they come near you.")
end
build()
