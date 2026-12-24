-- Body feedback. Part of Better Life (VINCO, PolyForm Noncommercial 1.0.0).
-- What your state is can be seen on your character and felt on the screen. Every piece has its own switch, writes a
-- line to the log the first time it calls the game, and is taken back when it is switched off:
--   sweat          PED::SET_PED_SWEAT (corroborated): running and the midday heat. The game makes your character sweat by
--                  itself (seen on 2026-12-22, read with PED::_0x3EBFABE9D5A7677E): this part only adds to it, and lets
--                  the game dry what it added
--   wet clothes    PED::SET_PED_WETNESS_HEIGHT 1.0 and _SET_PED_WETNESS_AMOUNT 0..1 (the game's scripts always pass
--                  1.0 as the height), CLEAR_PED_WETNESS. Clothes stay wet as long as Needs says (event "body", wet),
--                  or by this part's own count of rain and water. The game's own value is read with PED::
--                  _0x4C68AA237855126A (_GET_PED_WETNESS_AMOUNT, "verified, high"): it counts when it is higher, and
--                  the log shows it before and after
--   the view       CAM::SHAKE_GAMEPLAY_CAM with JOLT_SHAKE, the one name of twelve that moves the view on this build (measured:
--                  2.8 degrees at strength 2, all others under 0.1). It is a short jolt, so it is given again every
--                  0.9 seconds. IS_GAMEPLAY_CAM_SHAKING always answers no and is not asked. Heavy breath sways the view, and
--                  while you aim a hurt arm (Injuries, event "wounds", arm) and frayed nerves (Needs, event "body", stress)
--                  do. Shivering when you are chilled is the same jolt twice as often, the midday heat and alcohol a slower one.
--                  Only one of them at a time: the strongest. This part is the one owner of that shake while it runs: Needs and Injuries leave it alone then
--   heartbeat      soft red bars at the edges of the screen, drawn by the menu (no game function)
--   tint           a faint colour over the picture: cold and wet, heat, weakness (drawn by the menu)
-- In testing:
--   the game's low-health look
--                  the screen effect "player_healthlow" (its hash is in the program) played with GRAPHICS::
--                  _ANIMPOSTFX_PLAY_TAG and _ANIMPOSTFX_SET_STRENGTH while a wound bleeds or you are badly hurt, and
--                  stopped again. If the game plays it by itself the log says so and this part leaves it alone
--   blood          PED::APPLY_PED_DAMAGE_PACK (corroborated, 149 calls), gone with CLEAR_PED_BLOOD_DAMAGE once every
--                  wound is bandaged. The three packs are the ones the game's scripts use most (by their hashes; the
--                  names are not known, nor what each looks like)
--   bleeding flag  PED::SET_PED_CONFIG_FLAG 117 (ForceBleeding) while a wound bleeds
--   limp           with a hurt leg or under 25 % health: flag 271 (ForceInjuredMovement), or PED::
--                  _FAKE_SET_PED_LOCO_INJURED (104 calls in the scripts, mostly with true and 1.0)
-- The two flag numbers are from the game's own list of ped script flags. It reads Needs (bars through
-- vh.better.level, event "body") and Injuries (event "wounds"); without them it works from your health alone.

local page = vh.page("Body feedback")
local function n(name, ...) return vh.native(name, ...) end
local cfg = vh.store.get("cfg", {})
local function def(k, v) if cfg[k] == nil then cfg[k] = v end end
def("sweat", true); def("wet", true); def("breath", true); def("pulse", true); def("tint", true); def("strength", 100)
def("blood", false); def("trail", false); def("limp", false); def("pack", 1)
def("more", true); def("aim", true); def("gamefx", false); def("limpway", 1)
local function save() vh.store.set("cfg", cfg) end
local function clamp(v, a, b) return v < a and a or v > b and b or v end
local function me() local p = n("PLAYER::PLAYER_PED_ID"); return p and p ~= 0 and p or nil end
local told = {}
local function once(key, text) if not told[key] then told[key] = true; vh.log("body-feel: " .. text) end end
local canDraw = vh.has("draw_rect")

local PACKS = {{"Pack 1 (15 uses in the scripts)", 0xFA2CAD42}, {"Pack 2 (10 uses)", 0xD7D636E5}, {"Pack 3 (9 uses)", 0x44FEF28F}}
local JOLT = vh.joaat("JOLT_SHAKE")
local FLAG_BLEED, FLAG_LIMP = 117, 271
local SWEAT_READ = "PED::_0x3EBFABE9D5A7677E"
local WET_READ, LOCO = "PED::_0x4C68AA237855126A", "PED::_FAKE_SET_PED_LOCO_INJURED"
local FX = vh.joaat("player_healthlow")
local function call(name, ...)                    -- a function the community named: never let it stop the part
  local ok, v = pcall(n, name, ...)
  if ok then return v end
end

-- ---------------------------------------------------------------------------------------------------- state
local exertion, wet, health = 0, 0, 1
local sweatSet, wetSet, wetAt, bloodSet, trailSet, limpSet, locoSet, fxOn, fxAmp, gameWet = nil, false, 0, false, false, false, false, false, 0, nil
local shakeOn, shakeAmp, nextJolt = false, 0, 0
local tintCol, pulse = nil, nil              -- what the frame draws: a colour, {period, strength}
local sign = "none"                         -- the one you feel now
local body = {wet = nil, cold = 0, stress = 0, at = -99999}
vh.on("body", function(_, v)
  if type(v) == "table" then body = {wet = tonumber(v.wet), cold = tonumber(v.cold) or 0, stress = tonumber(v.stress) or 0,
    chill = tonumber(v.chill) or 0, heat = tonumber(v.heat) or 0, drunk = tonumber(v.drunk) or 0, at = vh.ticks()} end
end)
local wounds = {count = 0, open = 0, bleed = 0, leg = false, arm = 0, at = 0, seen = -99999}
local function level(id) return vh.better and vh.better.level(id) or nil end

local function away() return n("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS") or n("CAM::IS_SCREEN_FADED_OUT") end
local function carOf(ped) local v = n("PED::GET_VEHICLE_PED_IS_USING", ped, false); return v and v ~= 0 and v or nil end

-- ---------------------------------------------------------------------------------------------------- blood, flags
local function applyBlood(ped, why)
  local pack = PACKS[cfg.pack] or PACKS[1]
  local amount = clamp(0.3 + 0.25 * wounds.count, 0.3, 1.0)
  n("PED::APPLY_PED_DAMAGE_PACK", ped, pack[2], amount, 1.0)
  bloodSet = true
  vh.log(string.format("body-feel: blood pack 0x%08X applied with %.2f (%s). In testing: tell us what shows", pack[2], amount, why))
end
local function clearBlood(ped, why)
  if not bloodSet then return end
  n("PED::CLEAR_PED_BLOOD_DAMAGE", ped)
  bloodSet = false
  vh.log("body-feel: blood cleared (" .. why .. ")")
end
local function flag(ped, id, on, was, name)
  if on == was then return was end
  n("PED::SET_PED_CONFIG_FLAG", ped, id, on)
  vh.log("body-feel: ped flag " .. id .. " (" .. name .. ") " .. (on and "on" or "off"))
  return on
end
vh.on("wounds", function(_, v)
  if type(v) ~= "table" then return end
  local before = wounds
  wounds = {count = tonumber(v.count) or 0, open = tonumber(v.open) or 0, bleed = tonumber(v.bleed) or 0, leg = v.leg == true,
            arm = tonumber(v.arm) or 0, at = tonumber(v.at) or 0, seen = vh.ticks()}
  local ped = me()
  if not ped then return end
  if cfg.blood and wounds.count > 0 and (wounds.count > before.count or wounds.at ~= before.at) and wounds.open > 0 then
    applyBlood(ped, "a new wound, " .. wounds.count .. " in all")
  end
  if wounds.open == 0 then clearBlood(ped, wounds.count == 0 and "no wound left" or "every wound is bandaged") end
end)

-- ---------------------------------------------------------------------------------------------------- the view
local function breath(now, want)
  if not cfg.breath then want = 0 end
  local every, name, k = 900, "out of breath", cfg.strength / 100
  local function rather(v, ms, what) if v > want then want, every, name = v, ms, what end end      -- one at a time, the strongest
  if cfg.more and now - body.at < 5000 then
    local chill, heat, drunk = body.chill or 0, body.heat or 0, body.drunk or 0
    if chill >= 60 then rather((0.15 + (chill - 60) / 40 * 0.25) * k, 450, "shivering") end
    if heat >= 60 then rather((0.2 + (heat - 60) / 40 * 0.3) * k, 1300, "too hot") end
    if drunk >= 40 then rather((0.2 + (drunk - 40) / 60 * 0.4) * k, 1600, "drunk") end
  end
  if cfg.aim and n("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX")) then
    -- a hurt arm and frayed nerves: this part owns the camera shake while it runs
    local arm = now - wounds.seen < 15000 and (wounds.arm >= 2 and 1.2 or wounds.arm == 1 and 0.6) or 0
    local nerves = now - body.at < 5000 and (body.stress >= 80 and 0.8 or body.stress >= 55 and 0.4) or 0
    rather(arm * k, 900, "a hurt arm") rather(nerves * k, 900, "nerves")
  end
  sign = want > 0.03 and name or "none"
  if want > 0.03 then
    shakeAmp = want
    if not shakeOn or now >= nextJolt then       -- a jolt in between would only pile up: the new strength counts from the next one on
      nextJolt = now + every
      n("CAM::SHAKE_GAMEPLAY_CAM", JOLT, want)
      once("shake", string.format("the view: JOLT_SHAKE asked for with %.2f, again every %d ms, %s", want, every, name))
    end
    shakeOn = true
  elseif shakeOn then
    n("CAM::STOP_GAMEPLAY_CAM_SHAKING", true)
    shakeOn = false
  end
end

-- ---------------------------------------------------------------------------------------------------- four times a second
local nextTick, lastTick, nextWet, nextSweat, hour, nextHour = 0, 0, 0, 0, 12, 0
local function tick(now)
  local ped = me()
  if not ped or away() or n("ENTITY::IS_ENTITY_DEAD", ped) then tintCol, pulse = nil, nil; return end
  local dt = clamp((now - lastTick) / 1000, 0, 1)
  lastTick = now
  if now >= nextHour then nextHour = now + 5000; hour = n("CLOCK::GET_CLOCK_HOURS") or 12 end
  local car = carOf(ped)
  local inWater = n("ENTITY::IS_ENTITY_IN_WATER", ped) and not car
  local roof = car ~= nil or (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped) or 0) ~= 0
  local rain = tonumber(n("MISC::GET_RAIN_LEVEL")) or 0
  local max = n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false) or 0
  health = max > 0 and clamp((n("ENTITY::GET_ENTITY_HEALTH", ped) or 0) / max, 0, 1) or 1
  local strength = cfg.strength / 100

  -- exertion: up while you sprint or swim, down at rest
  local hot = hour >= 11 and hour < 17 and rain < 0.1 and not roof
  if not car and n("TASK::IS_PED_SPRINTING", ped) then exertion = exertion + dt / 25
  elseif n("PED::IS_PED_SWIMMING", ped) then exertion = exertion + dt / 40
  else exertion = exertion - dt / (car and 40 or 60) end
  exertion = clamp(exertion, hot and 0.15 or 0, 1)

  -- wet: from Needs when it runs, else counted here
  local needs = body.wet and now - body.at < 5000
  if needs then wet = clamp(body.wet / 100, 0, 1)
  elseif inWater then wet = 1
  elseif rain > 0.1 and not roof then wet = clamp(wet + dt / 45 * math.min(1, rain + 0.3), 0, 1)
  else wet = clamp(wet - dt / (roof and 40 or 90), 0, 1) end

  if cfg.sweat and now >= nextSweat then
    nextSweat = now + 1000
    local s = inWater and 0 or math.floor(exertion * 20 + 0.5) / 20
    local game = call(SWEAT_READ, ped)
    game = type(game) == "number" and game >= 0 and game <= 1.5 and game or nil
    -- more than the game has: set. Less: only down to it when the higher value was ours
    if game and s > game + 0.04 or not game and s ~= (sweatSet or 0) or sweatSet and s < sweatSet - 0.04 and (not game or game <= sweatSet + 0.02) then
      n("PED::SET_PED_SWEAT", ped, s)
      once("sweat", string.format("sweat set to %.2f (PED::SET_PED_SWEAT), the game had %s; it follows your exertion from now on", s, game and string.format("%.2f", game) or "no answer"))
      sweatSet = s > 0 and s or nil
    end
  end
  if cfg.wet and now >= nextWet then
    nextWet = now + 4000
    local game = call(WET_READ, ped)
    gameWet = type(game) == "number" and game >= 0 and game <= 1 and game or nil
    if gameWet and gameWet > wet and not needs and not wetSet then wet = gameWet end   -- the game knows better, until this part wrote
    if wet >= 0.2 and not inWater then
      if not gameWet or math.abs(gameWet - wet) > 0.1 then
        n("PED::SET_PED_WETNESS_HEIGHT", ped, 1.0)
        n("PED::_SET_PED_WETNESS_AMOUNT", ped, wet)
        once("wet", string.format("wet clothes kept at %.0f %%: the game said %s before and %s after (PED::SET_PED_WETNESS_HEIGHT 1.0, _SET_PED_WETNESS_AMOUNT)",
          wet * 100, gameWet and string.format("%.2f", gameWet) or "nothing", tostring(call(WET_READ, ped))))
        wetSet = true
      end
    elseif wetSet and wet < 0.1 then
      n("PED::CLEAR_PED_WETNESS", ped)
      wetSet = false
      vh.log("body-feel: dry again (PED::CLEAR_PED_WETNESS)")
    end
  end

  -- heavy breath: out of breath, badly hurt, or a bar of Needs nearly empty
  local food, drink, rest = level("food"), level("drink"), level("rest")
  local weak = (food and food < 0.15 or drink and drink < 0.15 or rest and rest < 0.15) and 1 or 0
  local hurt = health < 0.3 and (0.3 - health) / 0.3 or 0
  local spent = exertion > 0.6 and (exertion - 0.6) / 0.4 or 0
  breath(now, clamp((0.4 * spent + 0.6 * hurt + 0.25 * weak) * strength, 0, 1.0))      -- the scripts shake with 0.02 to 1.0

  -- what the frame draws
  local bleeding = wounds.bleed > 0 and now - wounds.seen < 15000
  if cfg.pulse and canDraw and (health < 0.3 or bleeding) then
    pulse = {period = clamp(500 + 600 * health / 0.3, 500, 1100), strength = clamp((bleeding and 0.6 or 0.4) + hurt * 0.6, 0, 1) * strength}
  else pulse = nil end
  tintCol = nil
  if cfg.tint and canDraw then
    local col, f
    if body.cold > 0 and now - body.at < 5000 or wet >= 0.6 then col, f = 0x3A6EA500, wet >= 0.6 and wet or 0.6
    elseif exertion >= 0.8 or hot and exertion >= 0.5 then col, f = 0xC8782A00, exertion
    elseif weak > 0 then col, f = 0x20202000, 1 end
    if col then
      local a = math.floor(clamp(0x24 * f * strength, 0, 0x40) / 4) * 4
      if a > 0 then tintCol = col | a end
    end
  end

  -- in testing: the game's own low-health look, the bleeding flag and the limp
  local look = cfg.gamefx and (bleeding or health < 0.3)
  if look then
    if not fxOn then
      local was = call("GRAPHICS::_ANIMPOSTFX_IS_STACKHASH_PLAYING", FX)
      if was then once("fxgame", "the game plays its low-health look (player_healthlow) by itself at " .. math.floor(health * 100) .. " % health: left alone")
      else
        call("GRAPHICS::_ANIMPOSTFX_PLAY_TAG", FX)
        fxOn, fxAmp = true, -1
        vh.log("body-feel: the game's low-health look (player_healthlow) asked for, the game says playing = " .. tostring(call("GRAPHICS::_ANIMPOSTFX_IS_STACKHASH_PLAYING", FX)))
      end
    end
    local amp = clamp((bleeding and 0.5 or 0.3) + hurt * 0.7, 0, 1)
    if fxOn and math.abs(amp - fxAmp) >= 0.05 then call("GRAPHICS::_ANIMPOSTFX_SET_STRENGTH", FX, amp); fxAmp = amp end
  elseif fxOn then
    call("GRAPHICS::_ANIMPOSTFX_STOP_STACKHASH_POSTFX", FX)
    fxOn = false
    vh.log("body-feel: the game's low-health look stopped")
  end
  trailSet = flag(ped, FLAG_BLEED, cfg.trail and bleeding, trailSet, "ForceBleeding")
  local limp = cfg.limp and (health < 0.25 or wounds.leg and now - wounds.seen < 15000) or false
  limpSet = flag(ped, FLAG_LIMP, limp and cfg.limpway ~= 2, limpSet, "ForceInjuredMovement")
  local loco = limp and cfg.limpway == 2
  if loco ~= locoSet then
    call(LOCO, ped, loco, loco and 1.0 or 0.0)
    vh.log("body-feel: the game's injured walk " .. (loco and "on" or "off") .. " (" .. LOCO .. ")")
    locoSet = loco
  end
end

vh.on_frame(function()
  local now = vh.ticks()
  if now >= nextTick then nextTick = now + 250; tick(now) end
  if tintCol then vh.draw_rect(0, 0, 1, 1, tintCol) end
  if pulse then
    local p = (now % pulse.period) / pulse.period
    local beat = p < 0.18 and 1 - p / 0.18 or p >= 0.28 and p < 0.46 and (1 - (p - 0.28) / 0.18) * 0.7 or 0
    local a = math.floor(beat * 0x58 * pulse.strength / 8) * 8
    if a > 0 then
      vh.draw_rect(0, 0, 0.020, 1, 0xA0101000 | a)
      vh.draw_rect(0.980, 0, 0.020, 1, 0xA0101000 | a)
      vh.draw_rect(0.020, 0, 0.020, 1, 0xA0101000 | (a // 2))
      vh.draw_rect(0.960, 0, 0.020, 1, 0xA0101000 | (a // 2))
    end
  end
end)

-- ---------------------------------------------------------------------------------------------------- off: all of it back
local function reset(why, one)                   -- one: only a switch went off, the blood stays while its own is on
  local ped = me()
  if ped then
    if sweatSet and sweatSet > 0 then n("PED::SET_PED_SWEAT", ped, 0.0) end
    if wetSet then n("PED::CLEAR_PED_WETNESS", ped) end
    if not (one and cfg.blood) then clearBlood(ped, why) end
    trailSet = flag(ped, FLAG_BLEED, false, trailSet, "ForceBleeding")
    limpSet = flag(ped, FLAG_LIMP, false, limpSet, "ForceInjuredMovement")
    if locoSet then call(LOCO, ped, false, 0.0) end
  end
  if fxOn then call("GRAPHICS::_ANIMPOSTFX_STOP_STACKHASH_POSTFX", FX) end
  if shakeOn then n("CAM::STOP_GAMEPLAY_CAM_SHAKING", true) end
  sweatSet, wetSet, shakeOn, tintCol, pulse, locoSet, fxOn = nil, false, false, nil, nil, false, false
end
vh.on_stop(function() reset("the part is off") end)
vh.on("player_spawned", function()               -- a new body, or the old one alive again; the view would sway on
  reset("a new body")
  exertion, wet = 0, 0
end)

-- ---------------------------------------------------------------------------------------------------- page
local build
local function set(k, v) cfg[k] = v; save(); if v == false then reset("a switch went off", true) end; build() end
build = function()
  page:clear()
  page:section("Now")
  page:status("Exertion", function() return math.floor(exertion * 100 + 0.5) .. " %" end)
  page:status("Wet", function()
    return math.floor(wet * 100 + 0.5) .. " %" .. (body.wet and vh.ticks() - body.at < 5000 and " (from Needs)" or " (counted here)") ..
      (gameWet and string.format(", the game says %d %%", math.floor(gameWet * 100 + 0.5)) or "")
  end)
  page:status("Swaying view", function()
    return shakeOn and "sways now" or "steady"
  end)
  page:status("The strongest sign", function() return shakeOn and sign or "none" end)
  page:status("Wounds", function()
    return vh.ticks() - wounds.seen > 15000 and "Injuries is off or you have none" or (wounds.count .. ", " .. wounds.open .. " without a bandage")
  end)
  page:section("On your character")
  page:toggle("Sweat", cfg.sweat, function(v) set("sweat", v) end)
  page:help("Sprinting, swimming and the heat of the day make your character sweat; it dries when you rest.")
  page:toggle("Wet clothes", cfg.wet, function(v) set("wet", v) end)
  page:help("Clothes stay wet after rain or a swim for as long as Needs says. Without Needs this part counts rain and water itself.")
  page:section("On the screen")
  page:toggle("Heavy breath", cfg.breath, function(v) set("breath", v) end)
  page:help("The view sways when you are out of breath, badly hurt, or a bar of Needs is nearly empty.")
  page:toggle("Shivering, heat, alcohol", cfg.more, function(v) set("more", v) end)
  page:help("Needs tells how cold, hot or drunk you are. Only one sign at a time moves the view, the strongest.")
  page:toggle("Unsteady aim", cfg.aim, function(v) set("aim", v) end)
  page:help("While you aim: a hurt arm (Injuries) and frayed nerves (Needs) make the view sway. This part does it for both while it runs.")
  page:toggle("Heartbeat at the edges", cfg.pulse, function(v) set("pulse", v) end)
  page:help("Red at the edges of the screen in the rhythm of your pulse, under 30 % health or while a wound bleeds.")
  page:toggle("Tint", cfg.tint, function(v) set("tint", v) end)
  page:help("A faint colour over the picture: blue when you are soaked or have a cold, warm when you overheat, grey when you are weak.")
  page:slider("Strength", 25, 150, 25, cfg.strength, function(v) cfg.strength = v; save() end, "%")
  page:section("In testing")
  page:toggle("The game's own low-health look", cfg.gamefx, function(v) set("gamefx", v) end)
  page:help("The screen effect the game has for low health, also while a wound bleeds. The log says whether the game plays it by itself.")
  page:toggle("Blood on the body", cfg.blood, function(v) set("blood", v) end)
  page:help("Needs Injuries. A new wound puts blood on your character, and it is gone once every wound is bandaged. The three packs are the ones the game's own scripts use most: try what each one shows.")
  local packs = {}
  for i, e in ipairs(PACKS) do packs[i] = e[1] end
  if cfg.pack > #PACKS then cfg.pack = 1 end
  page:choice("Blood pack", packs, cfg.pack, function(i) cfg.pack = i; save() end)
  page:action("Try the blood pack now", function() local ped = me(); if ped then applyBlood(ped, "tried by hand") end end)
  page:action("Wash the blood off", function() local ped = me(); if ped then bloodSet = true; clearBlood(ped, "by hand") end end)
  page:toggle("Bleeding flag", cfg.trail, function(v) set("trail", v) end)
  page:help("Sets the game's own bleeding flag on your character while a wound bleeds. What it shows is not known yet.")
  page:toggle("Limp", cfg.limp, function(v) set("limp", v) end)
  page:choice("Limp by", {"The game's flag 271", "The game's injured walk"}, cfg.limpway, function(i) set("limpway", i) end)
  page:help("With a hurt leg or under 25 % health. Two ways to ask the game for it: tell us which one shows.")
end
build()
