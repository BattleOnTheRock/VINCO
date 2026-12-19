-- Pet dog: a dog of your own. It follows you, sits and stays, guards you, rides along in your car and is brought
-- back when it gets lost. It keeps its name and breed, and with "Bring my dog along" it comes back after a load.
-- Built-in mod of VINCO (MIT), off until you switch it on in MODS > Built-in. The dog is spawned, so SETTINGS > Labs >
-- experimental spawning must be ON. Ideas from GTA V mods (Pets V, DogDog, MyDog); no code taken from them.

local BREEDS = {
  {"Labrador", "crm_dog_retrieverlabrador_m_00"},
  {"German shepherd", "crm_dog_shepherdgerman_m_00"},
  {"Border collie", "crm_dog_collieborder_f_00"},
  {"Rottweiler", "crm_dog_rottweiler_m_00"},
  {"Boxer", "crm_dog_boxer_f_00"},
  {"French bulldog", "crm_dog_bulldogfrench_f_00"},
  {"Poodle", "crm_dog_poodlestandard_f_00"},
  {"Chihuahua", "crm_dog_chihuahua_f_00"},
}

local breed = vh.store.get("breed", 1)
if math.type(breed) ~= "integer" or not BREEDS[breed] then breed = 1 end
local name = vh.store.get("name", "Buddy")
local bringAlong = vh.store.get("bring_along", false)
local dog, mark
local mode = "follow"       -- follow, stay, guard
local nextTick, broughtAt = 0, 0
local target, targetUntil = nil, 0

local function n(native, ...) return vh.native(native, ...) end
local function myPed() return n("PLAYER::PLAYER_PED_ID") end
local function alive(e) return e ~= nil and n("ENTITY::DOES_ENTITY_EXIST", e) and not n("ENTITY::IS_ENTITY_DEAD", e) end
local function posOf(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function dist(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end

local function heel()
  n("TASK::CLEAR_PED_TASKS", dog, false, false)
  n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", dog, myPed(), {x = 0.8, y = -0.8, z = 0}, 3.0, -1, 1.5, true,
    false, false, false, false)
end

local function dropMark()
  if mark then vh.marker_remove(mark) end
  mark = nil
end

local function adopt()
  if alive(dog) then return vh.notify(name .. " is already with you") end
  local key = vh.find_model(BREEDS[breed][2])
  if not key then return vh.notify("Pet: dog model not found") end
  local me = myPed()
  local p = posOf(me)
  dog = vh.spawn_ped(key, {x = p.x + 1.0, y = p.y - 1.0, z = p.z}, n("ENTITY::GET_ENTITY_HEADING", me))
  if not dog then return vh.notify("Pet: could not be spawned (SETTINGS > Labs > experimental spawning on?)") end
  local group = n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", me)
  n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", dog, true, true)
  n("PED::SET_PED_RELATIONSHIP_GROUP_HASH", dog, group)
  n("ENTITY::SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP", dog, false, group)
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", dog, true)
  dropMark()
  mark = vh.marker_add_for(dog, "friendly")
  if mark then vh.marker_colour(mark, "light_blue") end
  mode = "follow"
  heel()
  vh.notify(name .. " the " .. BREEDS[breed][1] .. " is with you")
end

local function sendHome()
  if not alive(dog) then return vh.notify("Pet: no dog with you") end
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", dog, false)
  n("TASK::CLEAR_PED_TASKS", dog, false, false)
  n("TASK::TASK_WANDER_STANDARD", dog, 10.0, 0)  -- it trots off; the game tidies it up later
  dog = nil
  dropMark()
  vh.notify(name .. " went home")
end

local function follow()
  if not alive(dog) then return vh.notify("Pet: no dog with you") end
  mode = "follow"
  heel()
  vh.notify(name .. ": heel")
end

local function stay()
  if not alive(dog) then return vh.notify("Pet: no dog with you") end
  mode = "stay"
  n("TASK::CLEAR_PED_TASKS", dog, false, false)
  n("TASK::TASK_STAND_STILL", dog, -1)
  vh.notify(name .. ": stay")
end

local function toggleStay() if mode == "stay" then follow() else stay() end end

local function sic()
  if not alive(dog) then return vh.notify("Pet: no dog with you") end
  if not (alive(target) and vh.ticks() < targetUntil) then return vh.notify("Aim at a person first") end
  mode = "guard"
  n("TASK::TASK_COMBAT_PED", dog, target, 0, 0, 0, 0)
  vh.notify(name .. ": get them!")
end

local function rename()
  vh.ask_text("Your dog's name", name, function(text)
    if text and #text > 0 then
      name = text:sub(1, 24)
      vh.store.set("name", name)
      vh.notify("Your dog is called " .. name)
    end
  end)
end

-- Riding along: the dog takes a free seat when you drive off, and gets out next to you when you leave the car.
local function ride(me)
  local car = n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  local seat = n("PED::GET_VEHICLE_PED_IS_USING", dog, false)
  if car and not seat and dist(posOf(dog), posOf(me)) < 40 then
    for s = 0, 7 do
      if n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, s) then n("PED::SET_PED_INTO_VEHICLE", dog, car, s); break end
    end
  elseif not car and seat then
    n("TASK::TASK_LEAVE_ANY_VEHICLE", dog, 0, 0)
  end
  return car ~= nil
end

vh.on_frame(function()
  local now = vh.ticks()
  local me = myPed()
  if not me then return end
  local t = n("PED::GET_CURRENT_TARGET_FOR_PED", me)
  if t and t ~= dog then target, targetUntil = t, now + 30000 end
  if now < nextTick then return end
  nextTick = now + 1000

  if bringAlong and not dog and now - broughtAt > 15000 then
    broughtAt = now
    adopt()
    if not dog then  -- no spawning (Settings off) or no model: stop trying instead of a note every 15 s
      bringAlong = false
      vh.notify("Pet: 'Bring my dog along' paused until the next start - the dog could not be called")
    end
  end
  if dog and not alive(dog) then
    dog = nil
    dropMark()
    return vh.notify(name .. " is hurt and went home - call it again from the Pet page")
  end
  if not dog or mode == "stay" then return end
  if ride(me) then return end
  local d = dist(posOf(dog), posOf(me))
  if d > 80 then  -- lost: brought back next to you
    local p = posOf(me)
    n("ENTITY::SET_ENTITY_COORDS", dog, {x = p.x + 1.0, y = p.y - 1.0, z = p.z}, false, false, false, false, -1.0)
    heel()
  elseif mode == "guard" and (not alive(target) or d > 40) then
    mode = "follow"
    heel()
  elseif mode == "follow" and d > 6 then
    heel()
  end
end)

local page = vh.page("Pet dog")
local breedNames = {}
for i, b in ipairs(BREEDS) do breedNames[i] = b[1] end
page:choice("Breed", breedNames, breed, function(i)
  breed = i
  vh.store.set("breed", i)
end)
page:action("Call my dog", adopt)
page:action("Heel (follow me)", follow)
page:action("Sit and stay / come", toggleStay)
page:action("Get my target", sic)
page:action("Send home", sendHome)
page:action("Give it a name", rename)
page:toggle("Bring my dog along (after a load too)", bringAlong, function(on)
  bringAlong = on
  vh.store.set("bring_along", on)
end)
vh.hotkey("NUMPAD5", toggleStay)
page:info("Key (menu closed): numpad 5 = stay / come. Your target is the person you last aimed at (30 s).")
page:info("A new breed counts from the next call. Needs SETTINGS > Labs > experimental spawning ON. Untested in game.")
