-- Hardcore: the realism and difficulty wishes of the community in one mod (the wish lists
-- of 2026). Every part has its own switch; the levels Realistic and Hardcore set them
-- all at once, Custom keeps your own choice. Off puts the game's values back.
--   slow or no health regeneration         SET_PLAYER_HEALTH_RECHARGE_MULTIPLIER (corroborated)
--   more damage taken                      the health you lose is multiplied in Lua (no native guessed)
--   slow when badly hurt                   SET_PED_MAX_MOVE_BLEND_RATIO (measured in the game on 2026-12-27; the pace override did nothing)
--   short breath under water               SET_PED_MAX_TIME_UNDERWATER (corroborated)
--   deadly headshots (people around you)   _SET_PED_HEADSHOT_DAMAGE_MULTIPLIER (guide name, in testing)
--   shot cars stall instead of exploding   SET_DISABLE_VEHICLE_PETROL_TANK_FIRES / _DAMAGE, SET_FORCE_VEHICLE_
--                                          ENGINE_DAMAGE_BY_BULLET (corroborated)
--   hospital bill after dying              vh.cash_take after you are back (in testing)
--   seatbelt (Delete in a car)             an officer who stops you looks at it too (event "belt")
--                                          counted here: without the belt a crash costs health by the speed the car
--                                          lost at once. The game has no flag for it: number 32, which earlier
--                                          versions set (GTA V's "can fly through the windscreen"), is
--                                          PreventPedFromReactingToBeingJacked in this game's own list of flags
--   police remember your car               the car you were wanted in; seen in it again by police -> a star
--   speeding fines                         fast past police you can be seen by -> a fine or a star
--   missions                               the game's own values, no fine, no star, no bill: missions are free
--   one life, rule book, challenges        run.lua, with stage.lua; without them the part runs as it did before
-- Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS > Library. In testing.

local LEVELS = {"Off", "Realistic", "Hardcore", "Custom"}
local PRESET = {
  [2] = {regen = 2, damage = 2, limp = true, breath = 2, headshot = true, nofire = true, bill = 2, belt = true, apb = true, fines = true},
  [3] = {regen = 3, damage = 3, limp = true, breath = 3, headshot = true, nofire = true, bill = 3, belt = true, apb = true, fines = true},
}
local REGEN = {{"Normal", 1.0}, {"Slow", 0.25}, {"Off", 0.0}}
local DAMAGE = {{"Normal", 1.0}, {"x1.5", 1.5}, {"x2", 2.0}}
local BREATH = {{"Normal", 30.0}, {"20 s", 20.0}, {"10 s", 10.0}}
local BILL = {{"None", 0}, {"$500", 500}, {"$2,000", 2000}}
local cfg = vh.store.get("cfg", {level = 1, regen = 1, damage = 1, limp = false, breath = 1, headshot = false, nofire = false,
                                 bill = 1, belt = false, apb = false, fines = false})
local apb = vh.store.get("apb", nil)   -- {model, parts, until}
local belted, lastHealth, limping, died = false, nil, false, false
local beltCar, beltSpeed = nil, 0
local limpNow, beltWord = false, false   -- said by the look ten times a second: you limp right now; the word BELT is to be shown
local deaths, calm = vh.store.get("deaths", 0), vh.store.get("alive_best", 0)
local aliveSince = vh.ticks()
cfg.fine = cfg.fine or 250
cfg.apbTime = cfg.apbTime or 30
if cfg.story == nil then cfg.story = true end
if cfg.letter == nil then cfg.letter = true end
local story = false                    -- a mission of the game, and this part keeps out of it
local spared = false                             -- the last death was in such a mode
local modeWas = -99999                           -- the last word about such a mode, also that it is over: a death in it ends it
local modeAt = -99999                            -- a mode with rules of its own runs (Outbreak): it has its own way of being hard
vh.on("mode_on", function(_, v) if type(v) == "table" then modeWas = vh.ticks() modeAt = v.on == true and vh.ticks() or -99999 end end)
local function inMode() return vh.ticks() - modeAt < 10000 end      -- said every three seconds; a mod that ended in the middle says no end
local function inMission() return inMode() or cfg.story and vh.has("mission") and vh.mission() == true end
local legAt, nextBelt = -99999, 0      -- a hurt leg by Injuries (event "wounds"): it limps for itself then
vh.on("wounds", function(_, v) if type(v) == "table" and v.leg == true then legAt = vh.ticks() end end)
local touched = {}                     -- people and cars already set up: part and handle -> {part, entity, time}
local nextScan, nextLaw, lastFine, wantedCar = 0, 0, 0, nil

local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end
-- The part Bleeding out: you go down at its floor instead of dying. So no health is taken below that, and what is taken is told: it is no hit.
local downAt, downFloor = -99999, 0
vh.on("bleeding_out", function(_, v)
  if type(v) == "table" then downAt, downFloor = vh.ticks(), v.guard and tonumber(v.floor) or 0 end
end)
local function lowest() return vh.ticks() - downAt < 3000 and downFloor or 0 end
local function took(by) if by > 0 and lowest() > 0 then vh.emit("health_taken", {by = by}) end end
local function player() return n("PLAYER::GET_PLAYER_INDEX") end
local function myCar() local p = me(); local v = p and n("PED::GET_VEHICLE_PED_IS_USING", p, false); return v and v ~= 0 and v or nil end
local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function dist(a, b) local dx, dy, dz = a.x - b.x, a.y - b.y, a.z - b.z; return math.sqrt(dx * dx + dy * dy + dz * dz) end
local policeAt = -99999
local runs                             -- run.lua: one life, the rule book, challenges
local function on() return cfg.level ~= 1 end
local function save() vh.store.set("cfg", cfg) end
local function imperial() return vh.has("units") and vh.units() == "imperial" end

local function fingerprint(v)
  local parts = vh.vehicle_parts and vh.vehicle_parts(v) or {}
  table.sort(parts)
  return table.concat(parts, ",")
end
local isPolice
do                                                 -- without its second file the part runs all the same
  local text, why = vh.read_file("police.lua")
  local ok, asks = pcall(function() return (load(text, "=police")()(vh)) end)
  if ok then isPolice = asks else
    vh.log("hardcore: nobody counts as police until the next start, police.lua " .. (why or text and "is damaged" or "is not there"))
    isPolice = function() return false end
  end
end
local function copSees(radius)
  local p = me()
  for _, ped in ipairs(vh.nearby_people(radius, 24)) do
    if isPolice(ped) and n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", ped, p, true, false) then return ped end
  end
end

-- ---------------------------------------------------------------------------------------------------- set / reset
local function setUp(part, e, want)              -- a person or a car near you; want = false: as the game has it
  if part == "headshot" then return n("PED::_SET_PED_HEADSHOT_DAMAGE_MULTIPLIER", e, want and 10.0 or 1.0) end
  n("VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_FIRES", e, want)
  n("VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_DAMAGE", e, want)
  n("VEHICLE::SET_FORCE_VEHICLE_ENGINE_DAMAGE_BY_BULLET", e, want)
end
local function giveBack(all)                     -- those of a part that is off now
  for key, t in pairs(touched) do
    if all or not cfg[t[1]] then
      if n("ENTITY::DOES_ENTITY_EXIST", t[2]) then setUp(t[1], t[2], false) end
      touched[key] = nil
    end
  end
end
-- The body the breath and the limp were set on. Jason and Lucia are two bodies: when the other one is played, the one who is left gets the
-- game's values back, and the level is set on the new one.
local feltOn
local function letGo(p)                          -- the game's usual breath and pace
  n("PED::SET_PED_MAX_TIME_UNDERWATER", p, 30.0)
  n("PED::SET_PED_MAX_MOVE_BLEND_RATIO", p, 3.0)
end
local function applyPlayer()
  local p = me()
  if not p or story then return end               -- in a mission the game's own values stay; lookStory calls again after it
  if feltOn and feltOn ~= p then
    if n("ENTITY::DOES_ENTITY_EXIST", feltOn) then letGo(feltOn) end
    limping, belted, limpNow, beltWord = false, false, false, false
  end
  n("PLAYER::SET_PLAYER_HEALTH_RECHARGE_MULTIPLIER", player(), on() and REGEN[cfg.regen][2] or 1.0)
  local breath = on() and BREATH[cfg.breath][2]
  if breath then n("PED::SET_PED_MAX_TIME_UNDERWATER", p, breath) end
  feltOn = on() and p or nil
  if not (on() and cfg.limp) and limping then n("PED::SET_PED_MAX_MOVE_BLEND_RATIO", p, 3.0); limping, limpNow = false, false end
  if not (on() and cfg.belt) and belted then belted = false end
  giveBack(false)
end
local function body(p) if feltOn and feltOn ~= p then applyPlayer() end end      -- looked at ten times a second: the event may come later than the change
local function reset()
  local p = me()
  n("PLAYER::SET_PLAYER_HEALTH_RECHARGE_MULTIPLIER", player(), 1.0)
  if feltOn and feltOn ~= p and n("ENTITY::DOES_ENTITY_EXIST", feltOn) then letGo(feltOn) end
  if p then
    letGo(p)
    n("PED::SET_PED_CONFIG_FLAG", p, 32, false)     -- earlier versions set this flag as a seatbelt: it is another one here
  end
  feltOn = nil
  giveBack(true)
  limping, belted, limpNow, beltWord = false, false, false, false
end
local function setLevel(i)
  cfg.level = i
  if PRESET[i] then for k, v in pairs(PRESET[i]) do cfg[k] = v end end
  save()
  if i == 1 then reset() else applyPlayer() end
  vh.notify("Hardcore: " .. LEVELS[i])
end

-- ---------------------------------------------------------------------------------------------------- each frame
local function belt()          -- the key: only in a car, only with the part on
  local p = me()
  if not on() or not cfg.belt or not p or not myCar() then return end
  belted = not belted
  beltWord = not belted
  vh.notify(belted and "Seatbelt on" or "Seatbelt off")
end
local nextHurt, nextStory = 0, 0
local function lookStory(now)                    -- once a second: into a mission and out of it again
  if now < nextStory then return end
  nextStory = now + 1000
  local is = inMission()
  if is == story then return end
  story = is
  if not on() then return end
  vh.log("hardcore: " .. (story and "a mission: the game's own values" or "the mission is over, the level counts again"))
  if story then local was = belted reset() belted = was wantedCar = nil else lastHealth = nil applyPlayer() end
end
-- Caught by a camera or an officer: pay now, or the fine comes by letter and costs a fifth more
local function fine(speed)
  local sum = math.floor(cfg.fine)
  local over = imperial() and " (over 75 mph)" or " (over 120 kph)"
  local function pay()
    local ok = vh.cash_take(sum)
    if ok then vh.emit("expense", {from = "hardcore", what = "a speeding fine", sum = sum}) end
    vh.notify(ok and ("Speeding fine: $" .. sum .. over) or "Speeding - the police want a word")
    if not ok then n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", me(), 1) end
  end
  if not cfg.letter or not (vh.better and vh.better.running("economy")) then return pay() end
  local asked = vh.call{name = "Police", text = (imperial() and math.floor(speed * 2.23694 + 0.5) .. " mph" or math.floor(speed * 3.6 + 0.5) .. " kph") .. ". $" .. sum .. " now, or by letter with a fifth on top?", yes = "Pay now", no = "By letter", seconds = 15,
    on_answer = function(id)
      if id == "yes" then return pay() end
      local more = math.floor(sum * 1.2 + 0.5)
      vh.emit("bill", {from = "Police", what = "a speeding fine", amount = more, kind = "fine"})
      vh.notify("The fine comes by letter: $" .. more)
    end}
  if not asked then pay() end
end
-- What the part does it does ten times a second (vh.every), not in every picture. A picture only gets what the game forgets after one:
-- the slow pace of the limp, the two things that are drawn, and the shot run.lua has to see while a gun can jam.
vh.on_frame(function()
  local watch = runs ~= nil and not story and runs.watching()
  if not (watch or limpNow or beltWord) then return end
  if vh.has("paused") and vh.paused() then return end
  local p = me()
  if not p then return end
  if watch then runs.frame(p, vh.ticks()) end
  if limpNow then
    -- every frame, as Injuries and Needs do it: the game takes an override for one frame (set once it did nothing)
    if vh.ticks() - legAt > 15000 then n("PED::SET_PED_MAX_MOVE_BLEND_RATIO", p, 1.5) end
    vh.draw_rect(0, 0, 1, 1, 0x60000018)
  end
  -- the menu's speedometer has a light for the belt; this word is for whoever has none (vh.shown, the menu since 2026-12-24)
  if beltWord and not (vh.has("shown") and vh.shown("belt", true)) then vh.draw_text("BELT", 0.965, 0.94, 0.018, 0xFF6B6BFF, 1) end
end)
local function look()
  local p = me()
  limpNow, beltWord = false, false
  lookStory(vh.ticks())
  if not on() then return end
  if story then lastHealth = nil return end
  if not p or n("ENTITY::IS_ENTITY_DEAD", p) then lastHealth = nil; return end
  body(p)                                          -- another body than last time: the one before gets the game's values back
  local now = vh.ticks()
  local health = n("ENTITY::GET_ENTITY_HEALTH", p)
  local max = n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false)
  -- more damage: what was lost since the last look, once more times (factor - 1)
  local factor = DAMAGE[cfg.damage][2]
  if lastHealth and health < lastHealth and factor > 1 then
    local to = math.max(lowest(), health - math.floor((lastHealth - health) * (factor - 1) + 0.5))
    if to < health then
      took(health - to)
      health = to
      n("ENTITY::SET_ENTITY_HEALTH", p, health, nil, false, false)
    end
  end
  lastHealth = health
  if runs and now >= nextHurt then nextHurt = now + 1000; runs.hurt(p, health, max, now) end
  -- limp below 35 % of the health
  if cfg.limp and max > 0 then
    local hurt = health < max * 0.35
    if limping and not hurt then n("PED::SET_PED_MAX_MOVE_BLEND_RATIO", p, 3.0) end
    limping, limpNow = hurt, hurt                  -- the slow pace itself is given in every picture, above
  end
  -- the seatbelt: Delete in a car
  local car = myCar()
  if cfg.belt and car then
    beltWord = not belted
    if now >= nextBelt then nextBelt = now + 3000; vh.emit("belt", {on = belted}) end
    do                                              -- ten times a second, as this look comes: the speed the car lost at once
      local speed = n("ENTITY::GET_ENTITY_SPEED", car) or 0
      local lost = beltSpeed - speed
      if beltCar == car and not belted and beltSpeed > 10 and lost > 8 and max > 0 then
        local loss = math.floor(max * math.min(0.6, 0.08 + (lost - 8) / 40) + 0.5)
        local to = math.max(lost > 25 and 0 or 1, lowest(), health - loss)
        took(health - to)
        health = to
        n("ENTITY::SET_ENTITY_HEALTH", p, health, nil, false, false)
        lastHealth = health
        vh.log(string.format("hardcore: a crash without the seatbelt (%.0f to %.0f m/s), %d health lost", beltSpeed, speed, loss))
        vh.notify("No seatbelt: the crash hurt you")
      end
      beltCar, beltSpeed = car, speed
    end
  else
    beltCar = nil
    if belted and not car then belted = false end
  end
  -- every 2 s: the people and cars around you
  if now >= nextScan then
    nextScan = now + 2000
    if cfg.headshot then
      for _, ped in ipairs(vh.nearby_people(60, 24)) do
        local key = "headshot" .. tostring(ped)     -- the game hands out a new object each time: only its text stays the same
        if not touched[key] then setUp("headshot", ped, true); touched[key] = {"headshot", ped, now} end
      end
    end
    if cfg.nofire then
      local cars = vh.nearby_vehicles and vh.nearby_vehicles(60, 16) or {}
      if car then table.insert(cars, car) end
      for _, v in ipairs(cars) do
        local key = "nofire" .. tostring(v)
        if not touched[key] then setUp("nofire", v, true); touched[key] = {"nofire", v, now} end
      end
    end
    for h, t in pairs(touched) do if now - t[3] > 300000 then touched[h] = nil end end  -- handles get reused
  end
  -- every second: the law
  if now >= nextLaw then
    nextLaw = now + 1000
    local wanted = n("PLAYER::GET_PLAYER_WANTED_LEVEL", p)
    if cfg.apb then
      if wanted > 0 and car then wantedCar = {model = vh.model_key(car), parts = fingerprint(car)} end
      if wanted == 0 and wantedCar then
        apb = {model = wantedCar.model, parts = wantedCar.parts, till = os.time() + cfg.apbTime * 60}
        vh.store.set("apb", apb)
        wantedCar = nil
        vh.notify("Hardcore: the police have your car's description for " .. math.floor(cfg.apbTime) .. " minutes - change its parts or the car")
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
    if cfg.fines and now - policeAt > 15000 and wanted == 0 and car and now - lastFine > 60000 then
      local speed = n("ENTITY::GET_ENTITY_SPEED", car)
      local other = vh.better and vh.better.running and (vh.better.running("traffic-law") or vh.better.running("traffic-stop"))      -- they see to it: not two fines for one moment
      if not other and speed > 33.5 and copSees(35) then   -- 33.5 m/s = 120 kph / 75 mph
        lastFine = now
        if math.random() < 0.5 then
          fine(speed)
        else
          n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", p, 1)
          vh.notify("Speeding in front of the police")
        end
      end
    end
  end
end
vh.every(100, look)

vh.on("player_died", function()
  spared = vh.ticks() - modeWas < 10000
  if spared then died, belted, lastHealth = false, false, nil return end      -- no bill, and it does not count
  died, belted, lastHealth = not inMission(), false, nil      -- a failed mission has its price already
  if not on() then return end
  deaths, calm = deaths + 1, math.max(calm, (vh.ticks() - aliveSince) // 60000)
  vh.store.set("deaths", deaths)
  vh.store.set("alive_best", calm)
end)
local billed = -99999
-- A bill of the hospital (bills.lua): from the wallet, else from the account; only when neither holds it the rest is written off. A payment the
-- game refuses waits and is tried again. Economy hears of what was paid ("expense"). -> what to say about it
local whose = vh.has("read_file") and vh.read_file("whose.lua") and load(vh.read_file("whose.lua"), "=whose")()(vh) or nil      -- who is played: for the bills and for the run
local bills = whose and vh.read_file("bills.lua") and vh.read_file("purse.lua")
  and load(vh.read_file("bills.lua"), "=bills")()(vh, "hardcore", {paid = function(b) vh.emit("expense", {from = "hardcore", what = b.what, sum = b.sum, kind = "health"}) end,
    account = function() return cfg.account == true end, whose = whose}) or nil
local function hospitalBill(what, sum)
  if not bills then                               -- another host: as it always was
    local ok, why = vh.cash_take(sum)
    if ok then vh.emit("expense", {from = "hardcore", what = what, sum = sum, kind = "health"}) end
    return ok and "$" .. sum or "not paid: " .. tostring(why)
  end
  local how, part, why = bills.charge("Hospital", what, sum)
  return how == "wallet" and "$" .. sum or how == "account" and "$" .. sum .. " from your account" or how == "part" and "$" .. part .. " paid, the rest is written off"
    or how == "waits" and "$" .. sum .. " waits: " .. tostring(why) or "written off, your wallet is empty"
end
-- A save loaded while you lay dead: that death did not happen in it. Since 2026-12-26 the menu says why there is a new body; where it does
-- not, a load near it counts ("save_loaded" may come before or after "player_spawned").
local loadedAt = -99999
vh.on("save_loaded", function() loadedAt, died = vh.ticks(), false end)
vh.on("police_supremacy", function() policeAt = vh.ticks() end)   -- that mod pulls you over itself
vh.on("hospital_bill", function(_, v) if type(v) ~= "table" or v.from ~= "hardcore" then billed = vh.ticks() end end)      -- not our own word
vh.on("custody", function(_, v)                  -- they have you: nobody looks for the car any more
  if type(v) == "table" and v.on and (apb or wantedCar) then apb, wantedCar = nil, nil vh.store.set("apb", nil) end
end)
vh.on("player_spawned", function(_, v)
  local why, at = type(v) == "table" and v.why or nil, vh.ticks()
  local was = died and (why == nil or why == "death")
  died = false                                     -- also while the level is "As the game": else the next load after it is switched on would cost
  if not on() then return end
  applyPlayer()
  local bill = BILL[cfg.bill][2]
  if was and bill > 0 then
    vh.after(3000, function()
      if vh.ticks() - billed < 10000 or (why and loadedAt >= at or not why and vh.ticks() - loadedAt < 15000) then return end   -- the Injuries mod wrote the hospital bill already, or a save was loaded instead
      vh.notify("Hospital bill: " .. hospitalBill("a hospital bill", bill))
      vh.emit("hospital_bill", {from = "hardcore", sum = bill, amount = bill})      -- Hospital waits for the end of the dark first, and leaves its own out then
    end)
  end
  if spared then spared = false else aliveSince = vh.ticks() end
end)
vh.on_stop(reset)   -- switched off: the game's own values come back
vh.after(1000, function() if on() then applyPlayer() end end)

-- ---------------------------------------------------------------------------------------------------- page
local page = vh.page("Hardcore")
local build
do
  local text = vh.every and vh.has("read_file") and vh.read_file("stage.lua")
  local stage, more = text and load(text, "=stage"), text and load(vh.read_file("run.lua") or "", "=run")
  if stage and more then
    runs = more()(vh, {level = function(i) if cfg.level ~= i then setLevel(i) end end,
      bill = hospitalBill,
      heal = function(p) lastHealth = n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false); n("ENTITY::SET_ENTITY_HEALTH", p, lastHealth, nil, false, false) end}, stage()(vh, "hardcore"), whose)
  end
end
local function custom(k, v) cfg[k] = v; cfg.level = 4; save(); applyPlayer(); build() end
build = function()
  page:clear()
  page:section("Status")
  page:status("Alive for", function() return on() and (vh.ticks() - aliveSince) // 60000 .. " min, best " .. math.max(calm, (vh.ticks() - aliveSince) // 60000) .. " min" or "the level is Off" end)
  page:status("Deaths", function() return deaths end)
  if bills then page:status("Bills that wait (in testing)", function() return bills.word() end) end      -- in testing: a payment the game refused is kept and tried again
  page:status("Seatbelt", function() return not (on() and cfg.belt) and "not used" or belted and "on" or "off" end)
  page:status("Police look for your car", function() return apb and os.time() < (apb.till or 0) and (apb.till - os.time()) // 60 .. " min more" or "no" end)
  page:section("Level")
  page:choice("Level", LEVELS, cfg.level, function(i) setLevel(i); build() end)
  page:help("Realistic and Hardcore switch on every part below; changing one part makes it Custom. Off puts the game's values back.")
  page:toggle("Missions as the game has them", cfg.story, function(v) cfg.story = v; save(); nextStory = 0 end)
  page:help("In testing. In a mission nothing of this part counts: your health, your car and the police are as the game made them, and a failed mission brings no hospital bill.")
  if runs then runs.page(page, build) end
  page:section("Body")
  local names = function(t) local r = {}; for i, e in ipairs(t) do r[i] = e[1] end; return r end
  page:choice("Health regeneration", names(REGEN), cfg.regen, function(i) custom("regen", i) end)
  page:choice("Damage you take", names(DAMAGE), cfg.damage, function(i) custom("damage", i) end)
  page:toggle("Slow when badly hurt", cfg.limp, function(v) custom("limp", v) end)
  page:choice("Breath under water", names(BREATH), cfg.breath, function(i) custom("breath", i) end)
  page:choice("Hospital bill", names(BILL), cfg.bill, function(i) custom("bill", i) end)
  if bills then
    page:toggle("Bills may be paid from the account", cfg.account == true, function(v) cfg.account = v; save() end)
    page:help("In testing. On: a bill your wallet does not hold is booked from your account. Off: you pay what the wallet has and the rest is written off, as it was. Economy hears of what was paid either way.")
  end
  page:section("Weapons and cars")
  page:toggle("Headshots kill (people around you)", cfg.headshot, function(v) custom("headshot", v) end)
  page:toggle("Shot cars stall instead of exploding", cfg.nofire, function(v) custom("nofire", v) end)
  page:toggle("Seatbelt", cfg.belt, function(v) custom("belt", v) end)
  page:help("Without it a crash costs you health by the speed the car lost at once; a very hard one can kill. The key is below.")
  page:section("Police")
  page:toggle("Police remember your car", cfg.apb, function(v) custom("apb", v); if not v then apb = nil; vh.store.set("apb", nil) end end)
  page:slider("Remember it for", 5, 120, 5, cfg.apbTime, function(v) cfg.apbTime = v; save() end, "min")
  page:toggle("Speeding fines", cfg.fines, function(v) custom("fines", v) end)
  page:toggle("Pay now or by letter", cfg.letter, function(v) cfg.letter = v; save() end)
  page:help("In testing. With Economy you are asked. The letter costs a fifth more and lies among your bills. Off: the fine is taken at once.")
  page:slider("A fine costs", 50, 2000, 50, cfg.fine, function(v) cfg.fine = v; save() end, "$")
  page:action("Forget my car's description", function() apb = nil; wantedCar = nil; vh.store.set("apb", nil); vh.notify("Hardcore: description forgotten") end)
  page:section("Keys")
  page:key("belt", "Seatbelt on / off", "DELETE", belt)
end
build()
