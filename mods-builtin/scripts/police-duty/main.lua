-- Police duty: go on duty and the radio sends you after suspects nearby. A suspect runs: make them stop by aiming at
-- them or catching up on foot, keep them covered and they give up - then you cuff them. Some are armed and fight back.
-- Built-in mod of VINCO (MIT), off until you switch it on in MODS > Built-in. Suspects are spawned, so SETTINGS > Labs >
-- experimental spawning must be ON. Wear a uniform first if you like: ME > Look > Uniforms. Untested in game.

local MODELS = {
  "a_m_y_aa_streetwear_casual_mixed_mid_00", "a_m_y_aa_hiphop_casual_mixed_mid_00",
  "a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_motocrosscity_casual_mixed_mid_00",
}
local CALLS = {
  {text = "a shoplifter running from a store", armed = false, pay = 300},
  {text = "a car thief on foot", armed = false, pay = 400},
  {text = "a mugger with a knife", armed = "weapon_knife", pay = 550},
  {text = "an armed robbery suspect", armed = "weapon_pistol", pay = 800},
}
local onDuty = vh.store.get("on_duty", false)
local arrests = vh.store.get("arrests", 0)
local earned = vh.store.get("earned", 0)
local call            -- {suspect, mark, kind, started, covered, state}
local nextCall = 0
local nextTick = 0

local function n(name, ...) return vh.native(name, ...) end
local function myPed() return n("PLAYER::PLAYER_PED_ID") end
local function posOf(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function dist(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end
local function alive(e) return e and n("ENTITY::DOES_ENTITY_EXIST", e) and not n("ENTITY::IS_ENTITY_DEAD", e) end

local function schedule() nextCall = vh.ticks() + math.random(60, 150) * 1000 end

local function close(text, keepSuspect)
  if call.mark then vh.marker_remove(call.mark) end
  if call.suspect and n("ENTITY::DOES_ENTITY_EXIST", call.suspect) and not keepSuspect then
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", call.suspect, false)
    n("TASK::TASK_WANDER_STANDARD", call.suspect, 10.0, 0)
  end
  call = nil
  schedule()
  if text then vh.notify(text) end
end

local function pay(amount, what)
  local ok, why = vh.cash_add(amount)
  arrests = arrests + 1
  vh.store.set("arrests", arrests)
  if ok then
    earned = earned + amount
    vh.store.set("earned", earned)
  end
  close(ok and string.format("Police duty: %s - $%d", what, amount) or ("Police duty: " .. what .. ", not paid - " .. why), true)
end

local function dispatch()
  if call then return vh.notify("Police duty: finish the current call first") end
  local me = myPed()
  if not me or n("ENTITY::IS_ENTITY_DEAD", me) then return end
  local kind = CALLS[math.random(#CALLS)]
  local key = vh.find_model(MODELS[math.random(#MODELS)])
  local p = posOf(me)
  local a = math.random() * 2 * math.pi
  local r = math.random(45, 70)
  local at = {x = p.x + math.cos(a) * r, y = p.y + math.sin(a) * r, z = p.z + 2.0}
  local suspect = key and vh.spawn_ped(key, at, math.deg(a))
  if not suspect then
    schedule()
    return vh.notify("Police duty: no suspect could be placed - is SETTINGS > Labs > experimental spawning ON?")
  end
  n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", suspect, true)
  n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", suspect, true, true)
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", suspect, true)
  call = {suspect = suspect, kind = kind, started = vh.ticks(), covered = 0, state = "running"}
  call.mark = vh.marker_add_for(suspect, "objective")
  if call.mark then vh.marker_colour(call.mark, "red") end
  if kind.armed then
    vh.give_weapon(suspect, kind.armed)
    n("TASK::TASK_COMBAT_PED", suspect, me, 0, 0, 0, 0)
  else
    n("TASK::TASK_FLEE_PED", suspect, me, 100, -1)
  end
  n("PED::SET_PED_KEEP_TASK", suspect, true)
  vh.notify("Dispatch: " .. kind.text .. ", " .. r .. " m from you - marked on the map")
end

vh.on_frame(function()
  local now = vh.ticks()
  if now < nextTick then return end
  nextTick = now + 250
  if not call then
    if onDuty and nextCall > 0 and now >= nextCall then dispatch() end
    return
  end
  local me = myPed()
  if not me or n("ENTITY::IS_ENTITY_DEAD", me) then return close("Police duty: you are down - the call goes to another unit") end
  local s = call.suspect
  if not n("ENTITY::DOES_ENTITY_EXIST", s) then return close("Police duty: the suspect is gone") end
  if n("ENTITY::IS_ENTITY_DEAD", s) then
    if call.kind.armed then return pay(math.floor(call.kind.pay / 2), "armed suspect stopped (dead)") end
    return close("Police duty: the suspect died - no pay for an unarmed one")
  end
  local d = dist(posOf(me), posOf(s))
  if d > 250 then return close("Police duty: the suspect got away") end
  if now - call.started > 240000 then return close("Police duty: the call timed out") end
  local aiming = n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", n("PLAYER::GET_PLAYER_INDEX"), s)
  if call.state == "running" then
    if (aiming and d < 25) or (d < 3 and n("PED::IS_PED_ON_FOOT", me)) then
      n("TASK::CLEAR_PED_TASKS", s, true, false)
      n("TASK::TASK_HANDS_UP", s, -1, me, -1, 0)
      call.state = "hands up"
      call.covered = now
      vh.notify("Police duty: hands up! Keep them covered and walk up to cuff them")
    end
  elseif call.state == "hands up" then
    if d > 30 then
      call.state = "running"
      if call.kind.armed then n("TASK::TASK_COMBAT_PED", s, me, 0, 0, 0, 0) else n("TASK::TASK_FLEE_PED", s, me, 100, -1) end
      return vh.notify("Police duty: you let them go too far - they run again")
    end
    if d < 2.5 and n("PED::IS_PED_ON_FOOT", me) and now - call.covered > 1500 then
      n("PED::CUFF_PED", s)
      return pay(call.kind.pay, "suspect arrested")
    end
  end
end)

if onDuty then schedule() end

local page = vh.page("Police duty")
page:toggle("On duty (calls every 1-2.5 min)", onDuty, function(x)
  onDuty = x
  vh.store.set("on_duty", x)
  if x then schedule(); vh.notify("Police duty: on duty - wait for the radio")
  else nextCall = 0; vh.notify("Police duty: off duty") end
end)
page:action("Call me now", dispatch)
page:action("Give up this call", function()
  if not call then return vh.notify("Police duty: no call") end
  close("Police duty: call handed back")
end)
page:action("My record", function() vh.notify("Police duty: " .. arrests .. " suspects stopped, $" .. earned .. " earned") end)
page:info("Aim at a running suspect (within 25 m) or catch them on foot: hands up. Walk up to them to cuff them.")
page:info("$300-$800 per arrest; an armed suspect stopped for good pays half. Needs experimental spawning. Untested in game.")
