-- Partner: a companion who follows you, waits, attacks or holds the person you aimed at, plus an emergency call,
-- self-defence and saved vehicle spots. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), story mode only, off until you switch it on in
-- MODS > Library. The person and the police officers are spawned, so SETTINGS > Labs > experimental spawning must be ON.
-- Crew are people you employ, friends are your free time, the partner is your life: mood, wishes, home and quarrels are in life.lua.

local LOOKS = {
  {"Nightlife, woman", "a_f_y_aa_nightlife_casual_mixed_mid_00"}, {"Streetwear, man", "a_m_y_aa_streetwear_casual_mixed_mid_00"},
  {"Tourist, man", "a_m_y_aa_tourist_casual_mixed_mid_00"}, {"Hip-hop, man", "a_m_y_aa_hiphop_casual_mixed_mid_00"},
  {"Police officer", "s_m_x_ca_policeambient_00"}, {"The person I aimed at"}, {"Somebody I know"},
}
local look = vh.store.get("look", 1)
if not LOOKS[look] then look = 1 end
local lookKey = vh.store.get("look_key", nil)   -- the model of the person you aimed at
local POLICE_MODEL = "s_m_x_ca_policeambient_00"

local partner            -- the partner ped, or nil
local partnerMark        -- the partner's map marker
local following = false
local target, targetUntil = nil, 0
local suspect, policeAt = nil, 0
local officers, officersTill = {}, 0
local taken              -- whom the two officers on foot are after
local walkers = false    -- no patrol car: they come on foot
local cfg                -- the page's settings
local name = vh.store.get("name", "Partner")
local GUNS = {{"Pistol", 0x5875B5DC}, {"Revolver", 0x63900E61}, {"Submachine gun", 0x9B877501}, {"Assault rifle", 0x298D4E30}, {"None", 0}}
local HEALTH = {{"Ordinary", 200}, {"Sturdy", 450}, {"Hard to kill", 750}}      -- the first is what the game gives everybody; as in Crew
local driving            -- they drive you: {x, y, z}
local held               -- at gunpoint: {ped, till, at, side, aimAt}
local foe, foeTill = nil, 0
local defendUntil, shotUntil = 0, 0
local nextTick = 0
local spots = {}         -- saved vehicle spots: {key, x, y, z, h, vehicle}

local S = load(vh.read_file("stage.lua"), "=stage")()(vh, "partner")
local F = load(vh.read_file("free.lua"), "=free")()(vh, S)      -- is there room for a car, or does another one stand there
local L                  -- life.lua
local known = {}         -- the people Conversations knows: {{name, model}}

local function n(name, ...) return vh.native(name, ...) end
local function myPed() return n("PLAYER::PLAYER_PED_ID") end
local function alive(e)
  return e ~= nil and n("ENTITY::DOES_ENTITY_EXIST", e) and not n("ENTITY::IS_ENTITY_DEAD", e)
end
local function posOf(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function calm(ped) n("TASK::CLEAR_PED_TASKS", ped, false, false) end

-- After an emergency call: the patrol car of Better Life > City services, or the officers lead them off (arrest.lua).
local arrest
do                                                 -- without its second file the partner comes all the same, only the police do not
  local text, why = vh.read_file("arrest.lua")
  local ok, made = pcall(function()
    return load(text, "=arrest")()(vh, {n = n, log = function(line) vh.log("partner: " .. line) end, from = "partner", release = function(e) return vh.release(e) end})
  end)
  if ok then arrest = made else
    vh.log("partner: no emergency calls until the next start, arrest.lua " .. (why or text and "is damaged" or "is not there"))
    local function no() return false end
    arrest = {off = true, has = no, take = no, foot = no, state = function() end, stop = function() end, text = function() return "none yet" end}
  end
end

-- ---------- partner ----------

local function trail()
  local d = cfg.distance * 0.7
  n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", partner, myPed(), {x = -d, y = -d, z = 0},
    3.0, -1, 2.0, true, false, false, false, false)
end

local function follow()
  if not alive(partner) then return vh.notify("Partner: nobody with you - numpad 0 calls one") end
  following, foe, driving, held = true, nil, nil, nil
  calm(partner)
  trail()
  vh.notify("Partner: following")
end

local function dropMark()
  if partnerMark then vh.marker_remove(partnerMark) end
  partnerMark = nil
end

-- They walk off and are gone once you are away; without this they stood around for the rest of the session.
local function letGo(p)
  if not p or not n("ENTITY::DOES_ENTITY_EXIST", p) then return end
  if not n("ENTITY::IS_ENTITY_DEAD", p) then
    calm(p)
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
    if n("PED::GET_VEHICLE_PED_IS_USING", p, false) then n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0)
    else n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0) end
  end
  vh.release(p)
end

local function tellWith()
  local here = alive(partner)
  vh.emit("with", {from = "partner", kind = "partner", n = here and 1 or 0, seats = here and 1 or 0, names = {here and name or nil}})
end
local function myLook() return LOOKS[look][2] and vh.find_model(LOOKS[look][2]) or not LOOKS[look][2] and lookKey end
local cell, cellBack, backAt, cellTries = false, false, 0, 0      -- you serve a sentence; they were with you then: they are back when you are out
local function callOrDismiss(locked)
  if alive(partner) then
    letGo(partner)
    partner, following, held = nil, false, nil
    dropMark()
    tellWith()
    cellBack = locked == true
    return vh.notify(locked and name .. " waits for you outside" or "Partner: dismissed")
  end
  if cell then return vh.notify("Partner: nobody comes along into a cell") end
  if L.away() then return vh.notify(name .. " does not want to see you now. Say sorry on the page Partner") end
  local waiting = L.door()                          -- at your door: that is the same person
  if waiting and not waiting.over then S.leave(waiting, "called", "now") end
  local key = myLook()
  if not key then return vh.notify("Partner: model not found") end
  local me = myPed()
  local p = posOf(me)
  partner = vh.spawn_ped(key, F.stand({x = p.x + 1.5, y = p.y, z = p.z}, p), n("ENTITY::GET_ENTITY_HEADING", me))
  if not partner then return vh.notify("Partner: could not be spawned (SETTINGS > Labs > experimental spawning on?)") end
  local group = n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", me)
  n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", partner, true, true)
  n("PED::SET_PED_RELATIONSHIP_GROUP_HASH", partner, group)
  n("ENTITY::SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP", partner, false, group)
  local h = HEALTH[cfg.health][2]
  n("ENTITY::SET_ENTITY_MAX_HEALTH", partner, h)
  n("ENTITY::SET_ENTITY_HEALTH", partner, h, nil, false, false)
  if GUNS[cfg.gun][2] ~= 0 then vh.give_weapon(partner, GUNS[cfg.gun][2]) end
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", partner, true)
  dropMark()
  partnerMark = vh.marker_add_for(partner, "friendly")
  if partnerMark then vh.marker_name(partnerMark, name) end
  cellBack = false
  vh.emit("partner_called", {})
  tellWith()
  follow()
end

local function wait()
  if not alive(partner) then return vh.notify("Partner: nobody with you - numpad 0 calls one") end
  following, foe, driving, held = false, nil, nil, nil
  calm(partner)
  n("TASK::TASK_STAND_STILL", partner, -1)
  vh.notify("Partner: waiting")
end

-- The person you last aimed at is remembered for 30 seconds.
local function aimedAt()
  if alive(target) and vh.ticks() < targetUntil then
    local held, who = false, nil
    if vh.has("story_person") then held, who = vh.story_person(target) end
    if held and who ~= "mod" then return vh.notify("Partner: not this person") end      -- the story keeps its people; those of a mod or the menu are fair game
    return target
  end
  vh.notify("Aim at a person first")
end

local function attack()
  if not alive(partner) then return vh.notify("Partner: nobody with you - numpad 0 calls one") end
  local t = aimedAt()
  if not t then return end
  following = following or held ~= nil and held.follow
  held = nil
  foe, foeTill, driving = t, vh.ticks() + 60000, nil   -- following before: they come back to you after it; waiting: they stay there
  n("TASK::TASK_COMBAT_PED", partner, t, 0, 0, 0, 0)
  vh.notify("Partner: attacking")
end

-- They keep the gun on the person as long as it lasts. The game's own task for that walks somewhere while it aims, so they take a small
-- step to the side every few seconds. In testing: how it looks has not been seen yet.
local HOLD = 15000
local function aim(now)
  if GUNS[cfg.gun][2] == 0 or now < held.aimAt then return end
  held.aimAt, held.side = now + 2500, -held.side
  local p, t = held.at, posOf(held.ped)
  local dx, dy = t.x - p.x, t.y - p.y
  local d = math.max(0.1, math.sqrt(dx * dx + dy * dy))
  local to = {x = p.x - dy / d * 0.6 * held.side, y = p.y + dx / d * 0.6 * held.side, z = p.z}
  n("TASK::TASK_GO_TO_COORD_WHILE_AIMING_AT_COORD", partner, to, {x = t.x, y = t.y, z = t.z + 0.3}, 1.0, 0.5, 0, 0, 0, nil)
end
local function endHold(text)
  local back = held.follow                        -- they came along before: they do again
  held = nil
  if not alive(partner) then return end
  calm(partner)
  if back then following = true trail() else n("TASK::TASK_STAND_STILL", partner, -1) end
  if text then vh.notify("Partner: " .. text) end
end
local function holdStep(now)
  local t = held.ped
  if not alive(t) then return endHold("they are down") end
  local p, q = posOf(partner), posOf(t)
  if math.sqrt((p.x - q.x) ^ 2 + (p.y - q.y) ^ 2) > 40 then return endHold("they got away") end
  local state = arrest.state(t)
  if state == "here" or state == "foot" then return endHold("the police have them") end
  if (state or suspect == t) and now > held.till - 5000 then      -- called: until the officers are there
    held.till = now + HOLD
    n("TASK::TASK_HANDS_UP", t, HOLD, partner, -1, 0)
  end
  if now >= held.till then return endHold("lets them go") end
  aim(now)
end

local function holdUp()
  if not alive(partner) then return vh.notify("Partner: nobody with you - numpad 0 calls one") end
  local t = aimedAt()
  if not t then return end
  local along = following or held ~= nil and held.follow
  following, foe, driving = false, nil, nil
  calm(partner)
  n("TASK::TASK_STAND_STILL", partner, -1)
  n("TASK::TASK_HANDS_UP", t, HOLD, partner, -1, 0)
  held = {ped = t, till = vh.ticks() + HOLD, at = posOf(partner), side = 1, aimAt = 0, follow = along}
  vh.notify("Partner: holding them at gunpoint")
end

-- ---------- they drive ----------
-- You move to the passenger seat, they take the wheel to your waypoint; getting out or "Follow me" ends it.

local function waypoint()
  local w = n("MAP::_GET_WAYPOINT_COORDS")
  if w and (w.x ~= 0 or w.y ~= 0) then return w end
end
local function driveMe(to, words)                -- to: a place instead of your waypoint, words: what the notice calls it
  if not alive(partner) then return vh.notify("Partner: nobody with you - call one first") end
  local me = myPed()
  local car = n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  if not car then return vh.notify("Partner: get into a car first") end
  local w = to or waypoint()
  if not w then return vh.notify("Partner: set a waypoint on the map first") end
  if n("ENTITY::GET_ENTITY_SPEED", car) > 3 then return vh.notify("Partner: stop the car first") end
  local mine = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == me
  if mine then
    if n("PED::GET_VEHICLE_PED_IS_USING", partner, false) then n("PED::_WARP_PED_OUT_OF_VEHICLE", partner) end
    if not n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, 0) and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, 0) ~= partner then
      return vh.notify("Partner: the seat beside you is taken")
    end
  end
  vh.after(0, function()
    if mine then vh.wait(150); n("PED::SET_PED_INTO_VEHICLE", me, car, 0); vh.wait(150) end
    if not alive(partner) then return end
    n("PED::SET_PED_INTO_VEHICLE", partner, car, -1)
    n("PED::SET_DRIVER_ABILITY", partner, 1.0)
    n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", partner, car, {x = w.x, y = w.y, z = w.z or 0.0}, cfg.speed / 3.6, 0, 0, 786603, 12.0, 0.0)
    driving, held = {x = w.x, y = w.y, car = car}, nil
    following = true
    vh.notify(name .. " drives you " .. (words or "to your waypoint"))
  end)
end
-- "drive_me" of another mod: you must not drive any more (in testing: not yet seen in the game). Whoever is with you offers to take the wheel, and
-- "drive_me_state" says what came of it. After a yes they start as soon as you sit in a standing car and there is somewhere to go.
local wheel                                      -- a yes: {till, told}
local function goal()                            -- your waypoint, else the nearest home of yours
  local w = waypoint()
  if w then return w end
  local p, best, far = posOf(myPed()), nil, 1e9
  for _, x in ipairs(L.homes()) do
    local d = S.far(p, x)
    if d < far then best, far = {x = tonumber(x.x), y = tonumber(x.y), z = tonumber(x.z) or 0.0}, d end
  end
  if best then return best, "home" end
end
local function offerWheel(v)
  local function answer(ok, why) vh.emit("drive_me_state", {ok = ok, why = why}) end
  local me = myPed()
  if not cfg.wheel then return answer(false, "off") end
  if driving then return answer(true, "at the wheel") end
  if not alive(partner) or not me or L.away() or S.far(posOf(partner), posOf(me)) > 30 then return answer(false, "nobody with you") end
  if held or foe then return answer(false, "busy") end
  if vh.has("mission") and vh.mission() then return answer(false, "a mission") end
  local function take() wheel = {till = vh.ticks() + 120000} answer(true, "yes") end
  if v.agreed == true then return take() end       -- you said so where you were asked: not a second time
  if not vh.call{name = name, text = (goal() and "Give me the keys. I drive, you rest." or "Give me the keys. I drive. Set a point on the map, so I know where to.") .. " All right?", yes = "Here you are", no = "No, leave it", seconds = 20, on_answer = function(a)
    if a ~= "yes" then return answer(false, "no") end
    if not alive(partner) then return answer(false, "nobody with you") end
    take()
  end} then answer(false, "busy") end
end
vh.on("drive_me", function(_, v) if type(v) == "table" then offerWheel(v) end end)
local function wheelStep(me)
  if not wheel then return end
  if vh.ticks() > wheel.till or driving or not alive(partner) then wheel = nil return end
  local car = n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  if not car or n("ENTITY::GET_ENTITY_SPEED", car) > 3 then return end
  local to, words = goal()
  if not to then
    if not wheel.told then wheel.told = true vh.notify(name .. ": where to? Set a point on the map") end
    return
  end
  wheel = nil
  driveMe(to, words)
end
local function driveStep(me)       -- true: they are at the wheel, nothing else to do
  if not driving then return false end
  local p = posOf(me)
  if not n("ENTITY::DOES_ENTITY_EXIST", driving.car) or n("PED::GET_VEHICLE_PED_IS_USING", me, false) ~= driving.car then driving = nil; return false end
  if math.sqrt((p.x - driving.x) ^ 2 + (p.y - driving.y) ^ 2) < 25 then
    n("VEHICLE::BRING_VEHICLE_TO_HALT", driving.car, 6.0, 2, false, false)
    driving = nil
    vh.notify(name .. ": here we are")
    return false
  end
  return true
end

-- Someone fights you: your partner goes for them by themself.
local function defend(me, now)
  if foe then
    if alive(foe) and now < foeTill then return true end
    foe = nil
    if following then calm(partner); trail() end
    return false
  end
  if not cfg.defend then return false end
  for _, p in ipairs(vh.nearby_people(45, 24)) do
    if p ~= partner and p ~= suspect and not n("ENTITY::IS_ENTITY_DEAD", p) and n("PED::IS_PED_IN_COMBAT", p, me) then
      foe, foeTill = p, now + 20000
      n("TASK::TASK_COMBAT_PED", partner, p, 0, 0, 0, 0)
      return true
    end
  end
  return false
end

-- ---------- emergency call ----------

local function emergencyCall()
  if arrest.off then return vh.notify("911: nobody is free right now") end
  if suspect then return vh.notify("The police are already on their way") end
  local t = aimedAt()
  if not t then return end
  if arrest.has(t) then return vh.notify("The police are already on their way") end
  if n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", t) then return vh.notify("Partner: not this person") end
  suspect, policeAt = t, vh.ticks() + 8000
  -- the patrol car first; when it cannot come, two officers on foot as before
  walkers = not arrest.take(t, {loose = true, refused = function() walkers = true return true end})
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
    if cop then n("TASK::TASK_ARREST_PED", cop, t); officers[#officers + 1] = cop end
  end
  if #officers == 0 then return vh.notify("911: nobody is free right now") end
  taken, officersTill = t, vh.ticks() + 90000
end
-- One of them is with the person: cuffs, and then they lead them off instead of leaving them there.
local function officersStep(now)
  local t = taken
  if not alive(t) or now > officersTill then
    for _, o in ipairs(officers) do letGo(o) end
    officers, taken = {}, nil
    return
  end
  local p = posOf(t)
  for _, o in ipairs(officers) do
    local q = alive(o) and posOf(o)
    if q and math.sqrt((p.x - q.x) ^ 2 + (p.y - q.y) ^ 2) < 2.2 then
      if not n("TASK::IS_PED_CUFFED", t) then n("TASK::CUFF_PED", t) end
      if arrest.foot(t, {cops = officers, copsMine = true}, "no patrol car came") then officers, taken = {}, nil end
      return
    end
  end
end

-- ---------- self-defence ----------
-- The API can't tell who attacked whom. Self-defence here: you get hurt, you haven't fired for 20 s and you aren't
-- wanted yet; then up to two stars are cleared for 20 s. More hits do not make it longer. Whoever shoots after the first pardon,
-- or has hurt an officer, is not defending themselves any more. In a mission nothing of it happens.

local isPolice = load(vh.read_file("police.lua"), "=police")()(vh)
local defence = {pardoned = false, mission = false, was = false}      -- mission: looked at once a second; was: it was one at the last look
local function hurtOfficer(me)
  local car = n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  for _, p in ipairs(vh.nearby_people(60, 24)) do
    if isPolice(p) and (n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, me, true, true) == true
      or car and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, car, true, true) == true) then return true end
  end
  return false
end
local function checkSelfDefence(now, me)
  if defence.mission then defendUntil, defence.was = 0, true return end
  if defence.was then defence.was = false n("ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY", me) end      -- hits of the mission do not count after it
  if n("PED::IS_PED_SHOOTING", me) and (now >= defendUntil or defence.pardoned) then defendUntil, shotUntil = 0, now + 20000 end
  if n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_PED", me) then
    n("ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY", me)
    if now >= shotUntil and now >= defendUntil and n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) == 0 then
      defendUntil, defence.pardoned = now + 20000, false
    end
  end
  if now < defendUntil then
    local stars = n("PLAYER::GET_PLAYER_WANTED_LEVEL", me)
    if stars > 0 and stars <= 2 then
      if hurtOfficer(me) then defendUntil, shotUntil = 0, now + 20000 return end
      defence.pardoned = true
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
  local spot, why
  for _, s in ipairs(spots) do
    if s.vehicle == v then spot = s end
  end
  if not spot then
    spot = {key = vh.model_key(v), vehicle = v}
    spots[#spots + 1] = spot
    spot.held, why = vh.adopt(v)                 -- the game does not clear it away, until the spot is forgotten or it is a wreck
    if not spot.held then vh.log("partner: the vehicle of a new spot is not held: " .. tostring(why)) end
  end
  local p = posOf(v)
  spot.x, spot.y, spot.z, spot.h = p.x, p.y, p.z, n("ENTITY::GET_ENTITY_HEADING", v)
  saveSpots()
  -- "mission" and "taken": a mission, the menu or another mod keeps it already
  if why and why ~= "mission" and why ~= "taken" then return vh.notify("Vehicle spot saved. The game may take this one away, then another of its kind stands there") end
  vh.notify("Vehicle spot saved")
end

local BAY = 2.3          -- metres to the next car that are enough: it goes back into its own bay
local function letVehicle(s)                     -- one this mod made or held: the game may have it (one you sit in stays yours)
  if (s.made or s.held) and s.vehicle then vh.release(s.vehicle) end
  s.vehicle, s.made, s.held = nil, nil, nil
end
local function restoreSpots(me)
  if vh.has("mission") and vh.mission() == true then return end
  local p, now = posOf(me), vh.ticks()
  for _, s in ipairs(spots) do
    if not alive(s.vehicle) and now >= (s.lookAt or 0) then
      local d = math.sqrt((p.x - s.x) ^ 2 + (p.y - s.y) ^ 2)
      if d > 60 and d < 250 then
        local ok, what = F.at(s, false, BAY)
        s.full = not ok or nil
        if ok then
          letVehicle(s)                          -- the wreck of the last one
          s.vehicle = vh.spawn_vehicle(s.key, {x = s.x, y = s.y, z = s.z}, s.h)
          s.made = s.vehicle ~= nil or nil
          if s.vehicle then n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", s.vehicle, true, true) else s.lookAt = now + 30000 end
          return  -- one per pass: spawn_vehicle waits a few frames
        end
        s.lookAt = now + 10000                   -- somebody stands there: the next spot, and this one again in ten seconds
        if d < 120 and not s.told then
          s.told = true
          vh.log("partner: a saved spot is taken by " .. tostring(what))
          vh.notify("Partner: somebody stands on a spot you saved. Your vehicle is back there as soon as it is free")
        end
      end
    end
  end
end

-- ---------- every frame ----------

local apartAt, stayed = -1e9, false                -- you are where nobody can come along: an ambulance, a patrol car, the hall of a hospital
vh.on("apart", function(_, v) if type(v) == "table" then apartAt = v.on == true and vh.ticks() or -1e9 end end)

vh.on_frame(function()
  local now = vh.ticks()
  local me = myPed()
  if not me then return end
  local t = n("PED::GET_CURRENT_TARGET_FOR_PED", me)
  if t and t ~= partner then target, targetUntil = t, now + 30000 end
  if cfg.self_defence then checkSelfDefence(now, me) end

  if now < nextTick then return end
  nextTick = now + 1000
  defence.mission = vh.has("mission") and vh.mission() == true
  if suspect then
    if walkers then if now >= policeAt then sendPolice() end
    elseif not arrest.has(suspect) or arrest.state(suspect) == "here" then suspect = nil end      -- the patrol car has them, or it is over
  end
  if #officers > 0 then officersStep(now) end
  if partner and not n("ENTITY::DOES_ENTITY_EXIST", partner) then      -- a load, or the game took them: nobody was shot
    partner, following, driving, foe, held = nil, false, nil, nil, nil
    dropMark()
    tellWith()
  end
  if partner and not alive(partner) then
    vh.release(partner)
    partner, following = nil, false
    dropMark()
    driving, foe, held = nil, nil, nil
    vh.notify(name .. " is down")
    L.fell()
    tellWith()
  end
  if cellBack and not cell and now >= backAt and not partner then      -- out of the cell: who was with you is there again
    if L.away() then cellBack = false                                   -- unless you quarrelled meanwhile
    elseif not (vh.has("mission") and vh.mission() == true) and not n("CAM::IS_SCREEN_FADED_OUT") then
      cellBack = false
      callOrDismiss()
      if not partner and cellTries < 2 then cellTries, cellBack, backAt = cellTries + 1, true, now + 30000 end      -- no room to stand just now: twice more
    end
  end
  if held then holdStep(now) end
  wheelStep(me)
  if partner and driveStep(me) then return restoreSpots(me) end
  if foe and not following and (not alive(foe) or now >= foeTill) then foe = nil; if partner then calm(partner); n("TASK::TASK_STAND_STILL", partner, -1) end end
  if now - apartAt < 8000 then                     -- else they got in beside the medic at the wheel
    if following and partner and not stayed then stayed = true; calm(partner); n("TASK::TASK_STAND_STILL", partner, -1) end
    return restoreSpots(me)
  end
  stayed = false
  if following and partner and not defend(me, now) then
    local mine = n("PED::GET_VEHICLE_PED_IS_USING", me, false)
    local theirs = n("PED::GET_VEHICLE_PED_IS_USING", partner, false)
    if mine and not theirs then
      local p, q = posOf(me), posOf(partner)
      if math.sqrt((p.x - q.x) ^ 2 + (p.y - q.y) ^ 2) > 60 and n("VEHICLE::IS_VEHICLE_SEAT_FREE", mine, 0) then
        return n("PED::SET_PED_INTO_VEHICLE", partner, mine, 0)   -- you drove off without them
      end
      n("TASK::TASK_ENTER_VEHICLE", partner, mine, 10000, 0, 2.0, 1)
    elseif not mine and theirs then
      n("TASK::TASK_LEAVE_VEHICLE", partner, theirs, 0, nil, 0, 0)
    elseif not mine then
      local p, q = posOf(me), posOf(partner)
      local d = math.sqrt((p.x - q.x) ^ 2 + (p.y - q.y) ^ 2 + (p.z - q.z) ^ 2)
      if d > 90 and not theirs then            -- left behind: back behind you, on the ground
        local h = n("ENTITY::GET_ENTITY_HEADING", me)
        n("ENTITY::SET_ENTITY_COORDS", partner, {x = p.x + math.sin(h) * 3, y = p.y - math.cos(h) * 3, z = p.z}, false, false, false, false, -1.0)
        calm(partner)
      end
      trail()
    end
  end
  restoreSpots(me)
end)

-- ---------- menu and keys ----------

vh.on("player_spawned", function() arrest.stop("the game was loaded"); suspect, held, cell, cellBack = nil, nil, false, false end)
local function stopAll()                            -- switched off: nobody and nothing of it stays, and the others hear that nobody is with you
  arrest.stop()
  L.stop()
  letGo(partner)
  partner, following, driving, foe, held, wheel = nil, false, nil, nil, nil, nil
  tellWith()
  for _, o in ipairs(officers) do letGo(o) end
  officers, taken = {}, nil
  for _, s in ipairs(spots) do letVehicle(s) end
end
vh.on_stop(function() stopAll() end)
vh.on("custody", function(_, v)                    -- nobody comes along into a cell, and who was with you is back when you are out
  if type(v) ~= "table" then return end
  local was = cell
  cell = v.on == true
  if cell and alive(partner) then callOrDismiss(true)
  elseif was and not cell and cellBack then backAt, cellTries = vh.ticks() + 8000, 0 end
end)
loadSpots()
L = load(vh.read_file("life.lua"), "=partner-life")()(vh, S, {
  partner = function() return alive(partner) and partner or nil end, name = function() return name end, cfg = function() return cfg or {} end,
  say = function(text) vh.notify("Partner: " .. text) end, model = myLook,
  busy = function() return foe ~= nil or held ~= nil or suspect ~= nil end,
  call = function() if not alive(partner) then callOrDismiss() end end,
  dismiss = function() if alive(partner) then callOrDismiss() end end,
})
vh.every(1000, function() L.step(vh.ticks()) end)
-- Come back here took you to where you were, and they were with you then: they are there again (the same way as after a cell).
vh.on("came_back", function(_, v)
  if type(v) ~= "table" or type(v.with) ~= "table" or alive(partner) or cell or L.away() then return end
  for _, kind in ipairs(v.with) do if kind == "partner" then cellBack, backAt, cellTries = true, vh.ticks() + 3000, 0 end end
end)
vh.on("with_ask", tellWith)
vh.every(10000, function() if partner then tellWith() end end)
vh.on("known", function(_, v) if type(v) == "table" and type(v.list) == "table" then known = v.list end end)
vh.on_talk(function(ped) if partner and ped == partner then return L.talk() end return false end)
vh.on("contacts_ask", function()                   -- in the phone's Contacts (Phone apps)
  if not L.heart().since then return end
  local mood = L.heart().mood
  local acts = {{act = "call", text = alive(partner) and "Go home for now" or "Come to me", why = L.away() and "Does not want to see you now" or nil}}
  if mood < 40 or L.away() then acts[2] = {act = "sorry", text = "Make up"} end
  vh.emit("contacts", {from = "partner", list = {{id = "partner", name = name, sub = L.word(mood), acts = acts}}})
end)
vh.on("contact_call", function(_, v)
  if type(v) ~= "table" or v.from ~= "partner" then return end
  if v.act == "call" then callOrDismiss() elseif v.act == "sorry" then L.makeUp() end
end)
local page = vh.page("Partner")
local lookNames = {}
for i, l in ipairs(LOOKS) do lookNames[i] = l[1] end
page:section("Status")
page:status("With you", function()
  if not alive(partner) then return "Nobody" end
  return name .. (driving and ", driving" or foe and ", fighting for you" or held and ", holding somebody" or following and ", following" or ", waiting")
end)
page:status("Health", function()
  if not alive(partner) then return "-" end
  return math.floor(100 * n("ENTITY::GET_ENTITY_HEALTH", partner) / math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", partner, false))) .. " %"
end)
page:status("Mood", function() local h = L.heart() return string.format("%s (%d)", L.word(h.mood), math.floor(h.mood)) .. (L.away() and ", not speaking to you" or "") end)
page:help("Grows with time together, wishes, shifts and good deeds. The police, bad deeds and a forgotten wish cost it. Below 25 there is a quarrel.")
page:status("Together", function() local d = L.days() return d and string.format("%d days", d) or "not yet" end)
page:help("Game days since the first one. From a mood of 50 they give their word for you, where somebody asks for it.")
page:status("Today's wish", function()
  local w = L.wish()
  if not w then return "none yet" end
  for _, x in ipairs(L.wishes) do if x.id == w.kind then return w.done and "done" or x.hint .. (w.left < x.stay and string.format(", %d s to go", w.left) or "") end end
end)
page:help("One each game day, after two minutes together. Nothing bad happens without it, it only makes them happy.")
page:status("Your target", function() return alive(target) and vh.ticks() < targetUntil and string.format("for %d s", (targetUntil - vh.ticks()) // 1000) or "none" end)
page:help("The person you last aimed at, for 30 seconds: Attack, Hold and the emergency call use it.")
page:section("Orders")
page:action("Call / dismiss partner", callOrDismiss)
page:action("Follow me", follow)
page:action("Wait here", wait)
page:action("Attack my target", attack)
page:action("Hold my target at gunpoint", holdUp)
page:help("For 15 seconds, or until the police have them when you called. Your partner keeps the gun on them. In testing.")
page:action("Drive me to my waypoint", driveMe)
page:help("In a standing car: you move to the passenger seat, they drive to the waypoint on your map.")
page:action("Patch them up", function()
  if not alive(partner) then return vh.notify("Partner: nobody with you") end
  n("ENTITY::SET_ENTITY_HEALTH", partner, n("ENTITY::GET_ENTITY_MAX_HEALTH", partner, false), nil, false, false)
  vh.notify(name .. " is patched up")
end)
page:action("Give flowers", function() if alive(partner) then L.flowers() else vh.notify("Partner: nobody with you") end end)
page:help("$80, once a game day. Every seven game days is your day: then they count for more.")
page:action("Make up", L.makeUp)
page:help("After a quarrel, or when the mood is below 40.")
page:action("Emergency call on my target", emergencyCall)
page:help("With Better Life > City services a patrol car comes and takes them away. Otherwise two officers on foot arrive after 8 seconds, arrest the person you aimed at and lead them off. In testing.")
page:status("Last arrest", arrest.text)
page:section("Who they are")
page:choice("Look (from the next call)", lookNames, look, function(i)
  look = i
  vh.store.set("look", i)
  if LOOKS[i][2] then return end
  if i == 7 then
    if #known == 0 then return vh.notify("Partner: nobody yet. Better Life > Conversations keeps the people you get to know") end
    local options = {}
    for k = 1, math.min(6, #known) do options[k] = {id = tostring(k), text = tostring(known[k].name):sub(1, 60)} end
    return vh.decide{title = "Who is it?", text = "Name and look are taken over.", options = options, confirm = "That one", cancel = "Nobody", seconds = 60, on_answer = function(id)
      local who = known[tonumber(id) or 0]
      local key = who and S.model(who.model)
      if not key then return end
      lookKey, name = key, tostring(who.name):sub(1, 24)
      vh.store.set("look_key", lookKey); vh.store.set("name", name)
      vh.notify("Your partner is " .. name)
    end}
  end
  if alive(target) and vh.ticks() < targetUntil then
    lookKey = vh.model_key(target)
    vh.store.set("look_key", lookKey)
    vh.notify("Partner: looks like the person you aimed at from the next call")
  elseif not lookKey then vh.notify("Partner: aim at a person first, then choose this again") end
end)
page:help("Somebody from PEOPLE > Nearby > Saved people: spawn them there, aim at them, then choose The person I aimed at. A mod cannot read that list itself.")
page:action("Give them a name", function()
  vh.ask_text("Your partner's name", name, function(text)
    if text and #text > 0 then name = text:sub(1, 24); vh.store.set("name", name); vh.notify("Your partner is " .. name) end
  end)
end)
local function labels(t) local r = {}; for i, e in ipairs(t) do r[i] = e[1] end; return r end
cfg = page:settings({
  {id = "gun", label = "Gun", section = "Settings", options = labels(GUNS), default = 1},
  {id = "health", label = "Health", options = labels(HEALTH), default = 1, help = "From the next call."},
  {id = "distance", label = "Keeps this far behind me", min = 1, max = 6, step = 0.5, default = 1.5, unit = "m"},
  {id = "defend", label = "Fights whoever fights me", default = true, help = "Your partner goes for people who attack you, without an order."},
  {id = "talks", label = "Says something on the way", default = true, help = "About every five minutes, about the place, the hour and what you are doing."},
  {id = "live", label = "Lives with me", default = true, help = "Waits at the door when you come home. Needs a home of yours (Better Life > Home and sleep)."},
  {id = "calls", label = "Calls me", default = true, help = "Once a game day at most, never in a mission or a chase."},
  {id = "rent", label = "Pays a part of the rent", default = true, help = "$120 each game day, as long as the mood is not below 40."},
  {id = "colleague", label = "Works my shifts with me", default = true, help = "A tenth more pay for each job you do together."},
  {id = "wheel", label = "Takes the wheel when I must not drive (in testing)", default = true, help = "After the police took your keys or your licence: whoever is with you offers to drive, to your waypoint or home."},
  {id = "speed", label = "Speed when they drive", min = 30, max = 160, step = 10, default = 70, unit = "kph"},
  {id = "self_defence", label = "Self-defence", default = true, was = vh.store.get("self_defence", nil),
   help = "You were hurt first and did not shoot: up to two stars are cleared for 20 seconds. It ends when you shoot after that, or hurt an officer."},
}, function(id, value)
  if id == "self_defence" then defendUntil = 0 end
  if id == "gun" and alive(partner) and GUNS[value][2] ~= 0 then vh.give_weapon(partner, GUNS[value][2]) end
end)
page:section("Parking spots")
page:status("Saved", function() return #spots end)
page:action("Save this vehicle's spot", saveSpot)
page:help("Where the vehicle you sit in stands now: a copy waits there whenever you come back. When somebody else stands there, it waits until the spot is free.")
page:status("Taken by somebody else", function() local c = 0 for _, s in ipairs(spots) do if s.full then c = c + 1 end end return c end)
page:action("Forget all spots", function() for _, s in ipairs(spots) do letVehicle(s) end spots = {}; saveSpots(); vh.notify("Partner: all vehicle spots forgotten") end)
page:section("Keys")
page:key("call", "Call / dismiss partner", "NUMPAD0", callOrDismiss)
page:key("follow", "Follow me", "NUMPAD1", follow)
page:key("wait", "Wait here", "NUMPAD2", wait)
page:key("attack", "Attack my target", "NUMPAD3", attack)
page:key("hold", "Hold my target at gunpoint", "NUMPAD4", holdUp)
page:key("police", "Emergency call on my target", "NUMPAD6", emergencyCall)
page:key("spot", "Save this vehicle's spot", "NUMPAD8", saveSpot)
page:key("talk", "Talk", nil, function() if not L.talk() then vh.notify("Partner: nobody with you") end end)
page:key("drive", "Drive me to my waypoint", nil, function() driveMe() end)
