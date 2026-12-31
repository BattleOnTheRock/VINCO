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
--   the view       turned a little in every picture (sway.lua): no shake of the game moves the picture on this build (twelve names,
--                  2026-12-25), turning it does. Only on foot. Heavy breath sways the view, and while you aim a hurt arm (Injuries,
--                  event "wounds", arm) and frayed nerves (Needs, event "body", stress) do. Shivering when you are chilled is quick
--                  and small, the midday heat and alcohol are slow. Only one of them at a time: the strongest. This part is the one
--                  owner of the swaying while it runs: Needs and Injuries leave it alone then
--   heartbeat      soft red bars at the edges of the screen, drawn by the menu (no game function)
--   tint           faintly over the picture: cold and wet, heat (the game's looks), a little darker when weak (drawn by the menu)
--   missions       paused in missions of the game: nothing of this part is on the screen or on your character then
-- In testing:
--   the picture    looks.lua: the game's own picture looks while you are badly hurt, dizzy, drunk, freezing or too hot
--   your posture   gesture.lua: when you stand still, your character shows how you are
--   the game's low-health look
--                  the screen effect "player_healthlow" (its hash is in the program) played with GRAPHICS::
--                  _ANIMPOSTFX_PLAY_TAG and _ANIMPOSTFX_SET_STRENGTH while a wound bleeds or you are badly hurt, and
--                  stopped again. If the game plays it by itself the log says so and this part leaves it alone
--   blood          PED::APPLY_PED_DAMAGE_PACK (corroborated, 149 calls), gone with CLEAR_PED_BLOOD_DAMAGE once every
--                  wound is bandaged. The three packs are the ones the game's scripts use most (by their hashes; the
--                  names are not known, nor what each looks like)
--   bleeding flag  PED::SET_PED_CONFIG_FLAG 117 (ForceBleeding) while a wound bleeds
-- There is no limp: flag 271, PED::_FAKE_SET_PED_LOCO_INJURED and the walk injured_generic were measured on 2026-12-27 (question 203), and with
-- none of the three do you walk any other way. The flag number is from the game's own list of ped script flags. It reads Needs (bars through
-- vh.better.level, event "body") and Injuries (event "wounds"); without them it works from your health alone.

local page = vh.page("Body feedback")
local function n(name, ...) return vh.native(name, ...) end
local cfg = vh.store.get("cfg", {})
local function def(k, v) if cfg[k] == nil then cfg[k] = v end end
def("sweat", true); def("wet", true); def("breath", true); def("pulse", true); def("tint", true); def("strength", 100)
def("blood", false); def("trail", false); def("pack", 1)
def("more", true); def("gamefx", false); def("story", true); def("gesture", false); def("look", true)
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, "body-feel")
local G = load(vh.read_file("gesture.lua"), "=gesture")()(vh, S)
local paused = false                       -- a mission of the game
local function save() vh.store.set("cfg", cfg) end
local function clamp(v, a, b) return v < a and a or v > b and b or v end
local function me() local p = n("PLAYER::PLAYER_PED_ID"); return p and p ~= 0 and p or nil end
local told = {}
local function once(key, text) if not told[key] then told[key] = true; vh.log("body-feel: " .. text) end end
local canDraw = vh.has("draw_rect")

local PACKS = {{"Pack 1 (15 uses in the scripts)", 0xFA2CAD42}, {"Pack 2 (10 uses)", 0xD7D636E5}, {"Pack 3 (9 uses)", 0x44FEF28F}}
local view = vh.has("read_file") and vh.read_file("sway.lua")      -- without the file the view stands still, everything else goes on
view = view and load(view, "=sway")()(vh) or {ask = function() end, frame = function() end, stop = function() end}
local FLAG_BLEED = 117
local SWEAT_READ = "PED::_0x3EBFABE9D5A7677E"
local WET_READ = "PED::_0x4C68AA237855126A"
local FX = vh.joaat("player_healthlow")
local reset                                       -- further down
local call
local looks = load(vh.read_file("looks.lua"), "=looks")()(vh, function(...) return call(...) end)
local bodyOn                                      -- the body the sweat, the blood, the flags and the walk stand on
function call(name, ...)                          -- a function the community named: never let it stop the part
  local ok, v = pcall(n, name, ...)
  if ok then return v end
end

-- ---------------------------------------------------------------------------------------------------- state
local exertion, wet, health = 0, 0, 1
local sweatSet, wetSet, wetAt, bloodSet, trailSet, fxOn, fxAmp, gameWet = nil, false, 0, false, false, false, 0, nil
local shakeOn, shakeAmp = false, 0
local tintCol, pulse = nil, nil              -- what the frame draws: a colour, {period, strength}
local sign = "none"                         -- the one you feel now
local body = {wet = nil, cold = 0, stress = 0, at = -99999}
vh.on("body", function(_, v)
  if type(v) == "table" then body = {wet = tonumber(v.wet), cold = tonumber(v.cold) or 0, stress = tonumber(v.stress) or 0,
    chill = tonumber(v.chill) or 0, heat = tonumber(v.heat) or 0, drunk = tonumber(v.drunk) or 0, ill = tonumber(v.ill) or 0, at = vh.ticks()} end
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
  wounds = {count = tonumber(v.count) or 0, open = tonumber(v.open) or 0, bleed = tonumber(v.bleed) or 0, leg = v.leg == true, dizzy = v.dizzy == true,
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
  local every, name, k = 2400, "out of breath", cfg.strength / 100
  local function rather(v, ms, what) if v > want then want, every, name = v, ms, what end end      -- one at a time, the strongest
  if cfg.more and now - body.at < 5000 then
    local chill, heat, drunk = body.chill or 0, body.heat or 0, body.drunk or 0
    if chill >= 60 then rather((0.15 + (chill - 60) / 40 * 0.25) * k, 380, "shivering") end
    if heat >= 60 then rather((0.2 + (heat - 60) / 40 * 0.3) * k, 4200, "too hot") end
    if drunk >= 40 then rather((0.2 + (drunk - 40) / 60 * 0.4) * k, 5200, "drunk") end
  end
  -- Never while you aim: turning the view then took the mouse out of your hand, and the weapon froze and jumped (2026-12-30).
  if n("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX")) then want = 0 end
  sign = want > 0.03 and name or "none"
  shakeOn = want > 0.03
  if shakeOn then
    shakeAmp = want
    once("shake", string.format("the view sways: strength %.2f, %d ms, %s", want, every, name))
  end
  view.ask(want, every)
end

-- ---------------------------------------------------------------------------------------------------- four times a second
local roomAt = -1e9                              -- Shops brought you into a room: the light in there is a look of the picture, too
vh.on("apart", function(_, v) if type(v) == "table" and v.from == "shops.rooms" then roomAt = v.on == true and vh.ticks() or -1e9 end end)
local downAt = -1e9                               -- Bleeding out says so once a second while you lie on the ground
vh.on("bleeding_out", function(_, v) if type(v) == "table" then downAt = v.down == true and vh.ticks() or -1e9 end end)
local function state()                            -- for gesture.lua: what Needs says while it speaks, and your own breath
  local on = vh.ticks() - body.at < 5000
  local held = vh.ticks() - downAt < 3000 and "down" or S.engaged()      -- on the ground, in a hospital bed or in a cell: nobody strikes a posture there
  return {exertion = exertion, chill = on and body.chill or 0, stress = on and body.stress or 0, drunk = on and body.drunk or 0, ill = on and body.ill or 0,
          held = held ~= "work" and held or nil}
end
local nextTick, lastTick, nextWet, nextSweat, hour, nextHour = 0, 0, 0, 0, 12, 0
local function tick(now)
  local ped = me()
  if not ped or away() or n("ENTITY::IS_ENTITY_DEAD", ped) then tintCol, pulse = nil, nil; looks.stop(); return end
  if bodyOn and bodyOn ~= ped then reset("another body") end
  bodyOn = ped
  local story = cfg.story and vh.has("mission") and vh.mission() == true
  if story ~= paused then
    paused = story
    vh.log("body-feel: " .. (paused and "paused, a mission" or "goes on, the mission is over"))
    if paused then reset("a mission", true) end
  end
  if paused then return end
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
  if cfg.pulse and (health < 0.3 or bleeding) then
    pulse = {period = clamp(500 + 600 * health / 0.3, 500, 1100), strength = clamp((bleeding and 0.6 or 0.4) + hurt * 0.6, 0, 1) * strength}
  else pulse = nil end
  tintCol = nil
  local told = now - body.at < 5000
  local soaked = cfg.tint and (body.cold > 0 and told or wet >= 0.6) and (wet >= 0.6 and wet or 0.6) or 0
  if cfg.look or cfg.tint or cfg.pulse then
    looks.tick(now, {beats = pulse ~= nil, wet = soaked, spent = cfg.tint and soaked == 0 and (exertion >= 0.8 or hot and exertion >= 0.5) and exertion or 0,
      hurt = cfg.look and (hurt > 0 or bleeding) and math.max(hurt, bleeding and 0.2 or 0) or 0, dizzy = cfg.look and wounds.dizzy and now - wounds.seen < 15000,
      drunk = cfg.look and told and body.drunk or 0, chill = cfg.look and told and body.chill or 0, heat = cfg.look and told and body.heat or 0}, strength, now - roomAt > 10000 and n("CAM::IS_GAMEPLAY_CAM_RENDERING") == true)
  end
  if cfg.tint and canDraw and weak > 0 then tintCol = math.floor(clamp(0x24 * strength, 0, 0x40) / 4) * 4 end      -- black, never a colour: looks.lua

  -- in testing: the game's own low-health look and the bleeding flag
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
  if cfg.gesture then G.tick(ped, now, state()) end
  trailSet = flag(ped, FLAG_BLEED, cfg.trail and bleeding, trailSet, "ForceBleeding")
end

vh.on_frame(function()
  local now = vh.ticks()
  if now >= nextTick then nextTick = now + 250; tick(now) end
  view.frame(now)
  if tintCol then vh.draw_rect(0, 0, 1, 1, tintCol) end
  if pulse then
    local p = (now % pulse.period) / pulse.period
    local beat = p < 0.18 and 1 - p / 0.18 or p >= 0.28 and p < 0.46 and (1 - (p - 0.28) / 0.18) * 0.7 or 0
    looks.beat(beat * 0.6 * pulse.strength)
  end
end)

-- ---------------------------------------------------------------------------------------------------- off: all of it back
reset = function(why, one)                       -- one: only a switch went off, the blood stays while its own is on
  local ped = me()
  -- Another body than the one all of it stands on (the other of the two is played): that one is cleaned, not the new one. Without this the
  -- one you left kept the bleeding flag and the sweat.
  if bodyOn and bodyOn ~= ped and n("ENTITY::DOES_ENTITY_EXIST", bodyOn) == true then ped = bodyOn end
  bodyOn = nil
  G.stop(ped)
  looks.stop()
  if ped then
    if sweatSet and sweatSet > 0 then n("PED::SET_PED_SWEAT", ped, 0.0) end
    if wetSet then n("PED::CLEAR_PED_WETNESS", ped) end
    if not (one and cfg.blood) then clearBlood(ped, why) end
    trailSet = flag(ped, FLAG_BLEED, false, trailSet, "ForceBleeding")
  end
  if fxOn then call("GRAPHICS::_ANIMPOSTFX_STOP_STACKHASH_POSTFX", FX) end
  view.stop()
  sweatSet, wetSet, shakeOn, tintCol, pulse, fxOn = nil, false, false, nil, nil, false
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
  page:status("You are", function() return paused and "paused for a mission" or G.word(state(), health) end)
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
  page:toggle("Pause in missions of the game", cfg.story, function(v) set("story", v) end)
  page:help("In testing. A mission looks as the game made it: no swaying view, no tint, nothing on your character.")
  page:section("On your character")
  page:toggle("Sweat", cfg.sweat, function(v) set("sweat", v) end)
  page:help("Sprinting, swimming and the heat of the day make your character sweat; it dries when you rest.")
  page:toggle("Wet clothes", cfg.wet, function(v) set("wet", v) end)
  page:help("Clothes stay wet after rain or a swim for as long as Needs says. Without Needs this part counts rain and water itself.")
  page:section("On the screen")
  page:toggle("Heavy breath", cfg.breath, function(v) set("breath", v) end)
  page:help("The view sways when you are out of breath, badly hurt, or a bar of Needs is nearly empty.")
  page:toggle("Shivering, heat, alcohol", cfg.more, function(v) set("more", v) end)
  page:help("Needs tells how cold, hot or drunk you are. Only one sign at a time moves the view, the strongest. While you aim the view is yours alone.")
  page:toggle("Heartbeat at the edges", cfg.pulse, function(v) set("pulse", v) end)
  page:help("The edges of the screen get darker in the rhythm of your pulse, under 30 % health or while a wound bleeds.")
  page:toggle("Tint", cfg.tint, function(v) set("tint", v) end)
  page:help("Faintly over the picture: bluish when you are soaked or have a cold, warmer when you overheat, a little darker when you are weak.")
  page:slider("Strength", 25, 150, 25, cfg.strength, function(v) cfg.strength = v; save() end, "%")
  page:section("In testing")
  page:toggle("The picture shows how you are", cfg.look, function(v) set("look", v) end)
  page:help("Dark edges when you are badly hurt or bleed, a blur when you are dizzy, a haze when you are drunk, bluish when you freeze, warmer in the heat. The game's own looks, one at a time. Follows Strength.")
  page:status("In the picture now", function() local k, v = looks.now() return k and ({hurt = "badly hurt", dizzy = "dizzy", drunk = "drunk", cold = "cold or wet", hot = "hot"})[k] .. string.format(", %d %%", math.floor(v * 100 + 0.5)) or "nothing" end)
  page:toggle("Stand as you feel", cfg.gesture, function(v) set("gesture", v) end)
  page:help("Stand still for four seconds: out of breath, freezing, ill, drunk or at the end of your nerves, your character shows it for some seconds. Any step ends it.")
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
end
build()
