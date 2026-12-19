-- Partner: a companion who follows you, waits, attacks or holds the person you aimed at, plus an emergency call,
-- self-defence and saved vehicle spots. Built-in mod of VINCO (MIT), story mode only, off until you switch it on in
-- MODS > Built-in. The person and the police officers are spawned, so SETTINGS > Labs > experimental spawning must be ON.
-- Ideas from GTA V mods (Partner In Crime, bodyguard menus); no code taken from them.

local PARTNER_MODEL = "a_f_y_aa_nightlife_casual_mixed_mid_00"
local POLICE_MODEL = "s_m_x_ca_policeambient_00"

local partner            -- the partner ped, or nil
local partnerMark        -- the partner's map marker
local following = false
local target, targetUntil = nil, 0
local suspect, policeAt = nil, 0
local selfDefence = vh.store.get("self_defence", true)
local defendUntil, shotUntil = 0, 0
local nextTick = 0
local spots = {}         -- saved vehicle spots: {key, x, y, z, h, vehicle}

local function n(name, ...) return vh.native(name, ...) end
local function myPed() return n("PLAYER::PLAYER_PED_ID") end
local function alive(e)
  return e ~= nil and n("ENTITY::DOES_ENTITY_EXIST", e) and not n("ENTITY::IS_ENTITY_DEAD", e)
end
local function posOf(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function calm(ped) n("TASK::CLEAR_PED_TASKS", ped, false, false) end

-- ---------- partner ----------

local function trail()
  n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", partner, myPed(), {x = -1.2, y = -1.2, z = 0},
    3.0, -1, 2.0, true, false, false, false, false)
end

local function follow()
  if not alive(partner) then return vh.notify("Partner: none") end
  following = true
  calm(partner)
  trail()
  vh.notify("Partner: following")
end

local function dropMark()
  if partnerMark then vh.marker_remove(partnerMark) end
  partnerMark = nil
end

local function callOrDismiss()
  if alive(partner) then
    calm(partner)
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", partner, false)
    partner, following = nil, false
    dropMark()
    return vh.notify("Partner: dismissed")
  end
  local key = vh.find_model(PARTNER_MODEL)
  if not key then return vh.notify("Partner: model not found") end
  local me = myPed()
  local p = posOf(me)
  partner = vh.spawn_ped(key, {x = p.x + 1.5, y = p.y, z = p.z}, n("ENTITY::GET_ENTITY_HEADING", me))
  if not partner then return vh.notify("Partner: could not be spawned (SETTINGS > Labs > experimental spawning on?)") end
  local group = n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", me)
  n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", partner, true, true)
  n("PED::SET_PED_RELATIONSHIP_GROUP_HASH", partner, group)
  n("ENTITY::SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP", partner, false, group)
  n("WEAPON::_GIVE_WEAPON_COLLECTION_TO_PED", partner, vh.joaat("LOADOUT_CHEAT_BASIC_WEAPONS"), vh.joaat("loadout"))
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", partner, true)
  dropMark()
  partnerMark = vh.marker_add_for(partner, "friendly")
  follow()
end

local function wait()
  if not alive(partner) then return vh.notify("Partner: none") end
  following = false
  calm(partner)
  n("TASK::TASK_STAND_STILL", partner, -1)
  vh.notify("Partner: waiting")
end

-- The person you last aimed at is remembered for 30 seconds.
local function aimedAt()
  if alive(target) and vh.ticks() < targetUntil then return target end
  vh.notify("Aim at a person first")
end

local function attack()
  if not alive(partner) then return vh.notify("Partner: none") end
  local t = aimedAt()
  if not t then return end
  following = false
  n("TASK::TASK_COMBAT_PED", partner, t, 0, 0, 0, 0)
  vh.notify("Partner: attacking")
end

local function holdUp()
  if not alive(partner) then return vh.notify("Partner: none") end
  local t = aimedAt()
  if not t then return end
  following = false
  calm(partner)
  n("TASK::TASK_STAND_STILL", partner, -1)
  n("TASK::TASK_HANDS_UP", t, 15000, partner, -1, 0)
  vh.notify("Partner: holding them at gunpoint")
end

-- ---------- emergency call ----------

local function emergencyCall()
  if suspect then return vh.notify("The police are already on their way") end
  local t = aimedAt()
  if not t then return end
  suspect, policeAt = t, vh.ticks() + 8000
  vh.notify("911: a patrol is on its way")
end

local function sendPolice()
  local t = suspect
  suspect = nil
  if not alive(t) then return end
  local key = vh.find_model(POLICE_MODEL)
  if not key then return vh.notify("Police model not found") end
  local p = posOf(t)
  for i = 0, 1 do
    local cop = vh.spawn_ped(key, {x = p.x + 18, y = p.y + i * 1.5, z = p.z}, 0)
    if cop then n("TASK::TASK_ARREST_PED", cop, t) end
  end
end

-- ---------- self-defence ----------
-- The API can't tell who attacked whom. Self-defence here: you get hurt, you haven't fired for 20 s and you aren't
-- wanted yet; then up to two stars are cleared for 20 s.

local function checkSelfDefence(now, me)
  if n("PED::IS_PED_SHOOTING", me) and now >= defendUntil then shotUntil = now + 20000 end
  if n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_PED", me) then
    n("ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY", me)
    if now >= shotUntil and n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) == 0 then
      defendUntil = now + 20000
    end
  end
  if now < defendUntil then
    local stars = n("PLAYER::GET_PLAYER_WANTED_LEVEL", me)
    if stars > 0 and stars <= 2 then
      n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me)
      vh.notify("Self-defence accepted")
    end
  end
end

-- ---------- saved vehicle spots (a boat at its berth, a car at its place) ----------

local function saveSpots()
  local list = {}
  for _, s in ipairs(spots) do list[#list + 1] = {key = s.key, x = s.x, y = s.y, z = s.z, h = s.h} end
  vh.store.set("spots", list)
end

local function loadSpots()
  for _, s in ipairs(vh.store.get("spots", {})) do
    if math.type(s.key) == "integer" then spots[#spots + 1] = {key = s.key, x = s.x, y = s.y, z = s.z, h = s.h} end
  end
end

local function saveSpot()
  local me = myPed()
  local v = n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  if not v then return vh.notify("Get in a vehicle first") end
  local spot
  for _, s in ipairs(spots) do
    if s.vehicle == v then spot = s end
  end
  if not spot then
    spot = {key = vh.model_key(v), vehicle = v}
    spots[#spots + 1] = spot
    n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", v, true, true)
  end
  local p = posOf(v)
  spot.x, spot.y, spot.z, spot.h = p.x, p.y, p.z, n("ENTITY::GET_ENTITY_HEADING", v)
  saveSpots()
  vh.notify("Vehicle spot saved")
end

local function restoreSpots(me)
  local p = posOf(me)
  for _, s in ipairs(spots) do
    if not alive(s.vehicle) then
      local d = math.sqrt((p.x - s.x) ^ 2 + (p.y - s.y) ^ 2)
      if d > 60 and d < 250 then
        s.vehicle = vh.spawn_vehicle(s.key, {x = s.x, y = s.y, z = s.z}, s.h)
        if s.vehicle then n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", s.vehicle, true, true) end
        return  -- one per pass: spawn_vehicle waits a few frames
      end
    end
  end
end

-- ---------- every frame ----------

vh.on_frame(function()
  local now = vh.ticks()
  local me = myPed()
  if not me then return end
  local t = n("PED::GET_CURRENT_TARGET_FOR_PED", me)
  if t and t ~= partner then target, targetUntil = t, now + 30000 end
  if selfDefence then checkSelfDefence(now, me) end

  if now < nextTick then return end
  nextTick = now + 1000
  if suspect and now >= policeAt then sendPolice() end
  if partner and not alive(partner) then
    partner, following = nil, false
    dropMark()
    vh.notify("Partner is down")
  end
  if following and partner then
    local mine = n("PED::GET_VEHICLE_PED_IS_USING", me, false)
    local theirs = n("PED::GET_VEHICLE_PED_IS_USING", partner, false)
    if mine and not theirs then
      n("TASK::TASK_ENTER_VEHICLE", partner, mine, 10000, 0, 2.0, 1)
    elseif not mine and theirs then
      n("TASK::TASK_LEAVE_VEHICLE", partner, theirs, 0, nil, 0, 0)
    elseif not mine then
      trail()
    end
  end
  restoreSpots(me)
end)

-- ---------- menu and keys ----------

loadSpots()
local page = vh.page("Partner")
local commands = {
  {"Call / dismiss partner", "NUMPAD0", callOrDismiss},
  {"Follow me", "NUMPAD1", follow},
  {"Wait here", "NUMPAD2", wait},
  {"Attack my target", "NUMPAD3", attack},
  {"Hold my target at gunpoint", "NUMPAD4", holdUp},
  {"Emergency call on my target", "NUMPAD6", emergencyCall},
  {"Save this vehicle's spot", "NUMPAD8", saveSpot},
}
for _, c in ipairs(commands) do
  page:action(c[1], c[3])
  vh.hotkey(c[2], c[3])
end
page:toggle("Self-defence", selfDefence, function(on)
  selfDefence, defendUntil = on, 0
  vh.store.set("self_defence", on)
end)
page:info("Keys (menu closed): numpad 0-4, 6, 8. Your target is the person you last aimed at (30 s).")
page:info("Needs SETTINGS > Labs > experimental spawning ON. Untested in game: tell us what works.")
