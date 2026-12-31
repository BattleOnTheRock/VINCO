-- Pet dog: a dog that belongs to you. It walks at your heel, waits where you tell it, runs ahead and back for you, defends you and
-- gets into your car. If you lose it, it turns up beside you. It learns tricks, wants food and exercise, and finds things (life.lua). It plays with a ball
-- and has ways of its own (play.lua). Name and breed are kept; "Bring my dog along" calls it after a load.
-- Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS > Library. The dog is spawned, so SETTINGS > Labs >
-- experimental spawning must be ON.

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
local cfg                   -- the page's settings
local bringPaused = false
local bond = vh.store.get("bond", 0)     -- minutes together and tricks: 100 is as close as it gets
local findAt, found = 0, vh.store.get("found", 0)
local foe, bondAt = nil, 0
local treat = vh.store.get("treat", true) ~= false
local function closer(by) bond = math.min(100, bond + by); vh.store.set("bond", bond) end
local dog, mark
local mode = "follow"       -- follow, stay, guard, fetch
local fetchTo, fetchUntil = nil, 0
local nextTick, broughtAt = 0, 0
local target, targetUntil = nil, 0
local prey                  -- the one it was sent after

local S = load(vh.read_file("stage.lua"), "=stage")()(vh, "pet")
local F = load(vh.read_file("free.lua"), "=free")()(vh, S)      -- called beside a parked car it does not stand on its bonnet
local P                     -- play.lua: the ball, and its own ways
local K                     -- work.lua: it works for another mod
local L                     -- life.lua: needs, tricks, the nose, watching, the clinic, the cat
local holdUntil = 0         -- it is busy with a trick or its bowl
local carried               -- "Carries what it finds": the thing in its mouth

local function n(native, ...) return vh.native(native, ...) end
local function myPed() return n("PLAYER::PLAYER_PED_ID") end
local function alive(e) return e ~= nil and n("ENTITY::DOES_ENTITY_EXIST", e) and not n("ENTITY::IS_ENTITY_DEAD", e) end
local function posOf(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function dist(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end

local tricks                -- the second page
local function tricksPage()
  if not tricks then return end
  tricks:clear()
  tricks:section("Tricks")
  tricks:status("Treats, dog food", function() local x = L.need() return math.floor(x.treats) .. ", " .. math.floor(x.portions) end)
  tricks:toggle("Give a treat for each try", treat, function(on) treat = on; vh.store.set("treat", on) end)
  tricks:help("Practice with a treat takes a trick from 20 to 95 % in 20 tries, without one it takes 75. What it has learned stays.")
  for _, t in ipairs(L.list()) do
    tricks:action("Trick: " .. t[2], function() L.trick(t, treat) end)
    tricks:status("How well: " .. t[2], function() return string.format("%d %%", math.floor(L.skill(t))) end)
  end
  if #L.missing() > 0 then tricks:info("Your game does not show: " .. table.concat(L.missing(), ", "):lower() .. ".") end
  tricks:section("Food")
  tricks:action("Buy ten treats", L.buyTreats)
  tricks:help("$20. With Better Life > Economy the price goes with everything else.")
  tricks:action("Buy ten portions of dog food", L.buyFood)
  tricks:help("$30. A portion fills the bowl once.")
  tricks:section("A cat for your home")
  tricks:status("Your cat", function() local c = L.cat() return c and c.name .. (L.puss() and " is here" or " is at home") or "none" end)
  if L.cat() then
    tricks:action("Name the cat", L.nameCat)
    tricks:action("Give the cat away", L.giveCat)
    tricks:help("It waits at the door of each home of yours. Stroke it with the key beside it: that calms you.")
  else
    tricks:action("Take in a cat", L.adoptCat)
    tricks:help("$180. Stand at the door of a home of yours. Needs Better Life > Home and sleep.")
  end
  tricks:help("Other animals for your homes: Better Life > Home and sleep, the page of a home in the app Homes, Animals. A dog from there stays at home.")
end

local heelAt = 0
local function heel()
  foe, heelAt = nil, vh.ticks()
  n("TASK::CLEAR_PED_TASKS", dog, false, false)
  local d = cfg.distance * 0.7
  n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", dog, myPed(), {x = d, y = -d, z = 0}, 3.0, -1, 1.5, true,
    false, false, false, false)
end

local function dropMark()
  if mark then vh.marker_remove(mark) end
  mark = nil
end

local function letGo()
  if carried then vh.delete(carried); carried = nil end
end
local cell, cellHad, cellBack = false, false, false      -- you serve a sentence: no dog in a cell. It was with you before: it is back when you are out
local function tellWith() vh.emit("with", {from = "pet", kind = "pet", n = alive(dog) and 1 or 0, seats = alive(dog) and cfg.ride and 1 or 0, names = {alive(dog) and name or nil}}) end
local function adopt()
  if alive(dog) then return vh.notify(name .. " is already with you") end
  if cell then return vh.notify(name .. " cannot come into a cell. It waits at home") end
  if L.hurt() then return vh.notify(name .. " is hurt. The animal clinic helps at once, else it takes a game day") end
  local key = vh.find_model(BREEDS[breed][2])
  if not key then return vh.notify("Pet: dog model not found") end
  local me = myPed()
  local p = posOf(me)
  dog = vh.spawn_ped(key, F.stand({x = p.x + 1.0, y = p.y - 1.0, z = p.z}, p), n("ENTITY::GET_ENTITY_HEADING", me))
  if not dog then return vh.notify("Pet: could not be spawned (SETTINGS > Labs > experimental spawning on?)") end
  local group = n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", me)
  n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", dog, true, true)
  n("PED::SET_PED_RELATIONSHIP_GROUP_HASH", dog, group)
  n("ENTITY::SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP", dog, false, group)
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", dog, true)
  dropMark()
  mark = vh.marker_add_for(dog, "friendly")
  if mark then vh.marker_colour(mark, "light_blue") end
  mode, bringPaused, holdUntil = "follow", false, 0
  heel()
  vh.emit("pet_called", {})
  tellWith()
  vh.notify(name .. " the " .. BREEDS[breed][1] .. " is with you")
end

local function sendHome()
  if not alive(dog) then return vh.notify("Pet: no dog with you") end
  L.endHunt(false)
  letGo()
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", dog, false)
  n("TASK::CLEAR_PED_TASKS", dog, false, false)
  if n("PED::GET_VEHICLE_PED_IS_USING", dog, false) then n("TASK::TASK_LEAVE_ANY_VEHICLE", dog, 0, 0)
  else n("TASK::TASK_WANDER_STANDARD", dog, 10.0, 0) end  -- it trots off and is gone once you are away
  vh.release(dog)
  dog, bringPaused = nil, true                   -- "Bring my dog along" waits until you call it again
  dropMark()
  tellWith()
  vh.notify(name .. " went home")
end

local function follow()
  if not alive(dog) then return vh.notify("Pet: no dog with you") end
  L.endHunt(false)
  mode, holdUntil = "follow", 0
  heel()
  vh.notify(name .. ": heel")
end

local function stay()
  if not alive(dog) then return vh.notify("Pet: no dog with you") end
  L.endHunt(false)
  mode, foe = "stay", nil
  n("TASK::CLEAR_PED_TASKS", dog, false, false)
  n("TASK::TASK_STAND_STILL", dog, -1)
  vh.notify(name .. ": stay")
end

local function toggleStay() if mode == "stay" then follow() else stay() end end

local function sic()
  if not alive(dog) then return vh.notify("Pet: no dog with you") end
  if not (alive(target) and vh.ticks() < targetUntil) then return vh.notify("Aim at a person first") end
  local held, who = false, nil
  if vh.has("story_person") then held, who = vh.story_person(target) end
  if held and who ~= "mod" then return vh.notify("Pet: not this person") end      -- the story keeps its people; those of a mod (a bounty) may be fetched
  if not L.heeds() then return end
  L.endHunt(false)
  mode, prey, foe = "guard", target, nil
  n("TASK::TASK_COMBAT_PED", dog, target, 0, 0, 0, 0)
  vh.notify(name .. ": get them!")
end

-- Come here: straight to you, whatever it was doing, and it stays at your side.
local function come()
  if not alive(dog) then return vh.notify("Pet: no dog with you") end
  L.endHunt(false)
  mode, holdUntil = "follow", 0
  n("TASK::CLEAR_PED_TASKS", dog, false, false)
  local seat = n("PED::GET_VEHICLE_PED_IS_USING", dog, false)
  if seat then n("TASK::TASK_LEAVE_ANY_VEHICLE", dog, 0, 0) end
  heel()
  vh.notify(name .. ": come here")
end

-- Fetch: it runs 25 m the way you face, sniffs around for a moment and comes back to you.
local function runAhead(me)
  fetchTo.asked = vh.ticks()
  fetchUntil = vh.ticks() + 12000
  n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", dog, me, {x = 0, y = 25, z = 0}, 3.0, 9000, 1.5, false, false, false, false, false)
end
local function fetch()
  if not alive(dog) then return vh.notify("Pet: no dog with you") end
  local me = myPed()
  if n("PED::GET_VEHICLE_PED_IS_USING", me, false) then return vh.notify("Pet: get out of the car first") end
  if not L.heeds() then return end
  L.endHunt(false)
  local p, h = posOf(me), n("ENTITY::GET_ENTITY_HEADING", me)
  fetchTo = {x = p.x - math.sin(h) * 25, y = p.y + math.cos(h) * 25, z = p.z}
  mode, foe, holdUntil = "fetch", nil, 0          -- a trick before it no longer holds it back
  n("TASK::CLEAR_PED_TASKS", dog, false, false)
  runAhead(me)
  vh.notify(name .. ": fetch!")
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
  if car and not seat and cfg.ride and dist(posOf(dog), posOf(me)) < 40 and not P.board(car, dog) then
    for s = 0, 7 do
      if n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, s) then n("PED::SET_PED_INTO_VEHICLE", dog, car, s); break end
    end
  elseif not car and seat then
    n("TASK::TASK_LEAVE_ANY_VEHICLE", dog, 0, 0)
  end
  return car ~= nil
end

local apartAt = -1e9                              -- you are where nobody can come along: an ambulance, a patrol car, the hall of a hospital
vh.on("apart", function(_, v) if type(v) == "table" then apartAt = v.on == true and vh.ticks() or -1e9 end end)
vh.on_frame(function()
  local now = vh.ticks()
  local me = myPed()
  if not me then return end
  if P then P.frame(now) end
  local t = n("PED::GET_CURRENT_TARGET_FOR_PED", me)
  if t and t ~= dog then target, targetUntil = t, now + 30000 end
  if now < nextTick then return end
  nextTick = now + 1000

  -- Not into a cell, and not in the middle of a mission: it comes when that is over.
  if (cfg.bring_along and not bringPaused or cellBack) and not cell and not dog and not L.hurt() and now - broughtAt > 15000 and not (vh.has("mission") and vh.mission() == true) then
    local back = cellBack
    broughtAt, cellBack = now, false
    adopt()
    if not dog and not back then  -- no spawning (Settings off) or no model: stop trying instead of a note every 15 s
      bringPaused = true
      vh.notify("Pet: 'Bring my dog along' paused until the next start - the dog could not be called")
    end
  end
  if dog and not alive(dog) then
    local shot = n("ENTITY::DOES_ENTITY_EXIST", dog)               -- after a load it is not there at all
    vh.release(dog)
    dog = nil
    dropMark()
    letGo()
    tellWith()
    if shot and L.injure() then return vh.notify(name .. " is badly hurt and at home for a game day. The animal clinic makes it well at once") end
    if not shot then                               -- a load, or the game took it away: nobody hurt it. Until 2026-12-26 this said "is hurt" too
      if cfg.bring_along and not bringPaused then return end      -- it is back in a moment
      return vh.notify(name .. " is back at home - call it again from the Pet page")
    end
    return vh.notify(name .. " is hurt and went home - call it again from the Pet page")
  end
  if dog and now >= bondAt then bondAt = now + 60000; closer(1) end
  if not dog or mode == "stay" then return end
  if holdUntil > 0 and not foe then
    if now < holdUntil then return end
    holdUntil = 0
    if mode ~= "hunt" and mode ~= "ball" and mode ~= "work" then heel() end
  end
  if foe then                      -- somebody attacked you and the dog went for them
    if alive(foe) and dist(posOf(dog), posOf(me)) < 40 then return end
    foe, mode = nil, "follow"
    heel()
  elseif cfg.guard and mode == "follow" then
    for _, p in ipairs(vh.nearby_people(25, 16)) do
      if p ~= dog and not n("ENTITY::IS_ENTITY_DEAD", p) and n("PED::IS_PED_IN_COMBAT", p, me) then
        foe = p
        n("TASK::TASK_COMBAT_PED", dog, p, 0, 0, 0, 0)
        return
      end
    end
  end
  if mode == "hunt" or mode == "ball" or mode == "work" then return end      -- life.lua leads the way, play.lua has the ball, work.lua works
  if now - apartAt < 8000 then return end          -- it waits; else it sat on the seat of a medic
  if ride(me) then return end
  local d = dist(posOf(dog), posOf(me))
  if mode == "fetch" then
    if (fetchTo.again or 0) < 3 and now - fetchTo.asked > 2500 and dist(posOf(dog), fetchTo) >= 4 and n("ENTITY::GET_ENTITY_SPEED", dog) < 0.3 then
      fetchTo.again = (fetchTo.again or 0) + 1    -- it was still getting up from a trick, and the order was lost (seen on 2026-12-25)
      return runAhead(me)
    end
    if now > fetchUntil or dist(posOf(dog), fetchTo) < 4 then
      mode = "follow"
      heel()
      closer(2)
      -- a nose for lost money: the closer you two are, the more often; every five minutes at most
      if cfg.sniff and now >= findAt and math.random(100) <= 20 + bond // 2 then
        findAt = now + 300000
        local sum = math.random(1, 3 + bond // 10) * 5
        if vh.cash_add(sum) then
          found = found + sum
          vh.store.set("found", found)
          vh.emit("income", {from = "pet", what = "a wallet your dog found", sum = sum, kind = "gift"})
          return vh.notify(name .. " found a wallet with $" .. sum .. " in it")
        end
      end
      vh.notify(name .. " is on the way back")
    end
    return
  end
  if d > 80 then  -- lost: brought back next to you
    local p = posOf(me)
    n("ENTITY::SET_ENTITY_COORDS", dog, {x = p.x + 1.0, y = p.y - 1.0, z = p.z}, false, false, false, false, -1.0)
    heel()
  elseif mode == "guard" and (not alive(prey) or d > 40) then
    mode = "follow"
    heel()
  elseif mode == "follow" and d > 6 and (now - heelAt > 5000 or n("ENTITY::GET_ENTITY_SPEED", dog) < 0.5) then      -- on its way: not from the start every second
    heel()
  end
end)

L = load(vh.read_file("life.lua"), "=pet-life")()(vh, S, {
  dog = function() return alive(dog) and dog or nil end, mode = function() return mode end, setMode = function(m) mode, foe = m, nil end,
  name = function() return name end, bond = function() return bond end, closer = closer, say = function(text) vh.notify(text) end,
  cfg = function() return cfg or {} end, build = function() tricksPage() end,
  busy = function() return foe ~= nil or mode == "fetch" or mode == "guard" or mode == "ball" or mode == "work" or vh.ticks() < holdUntil end,
  hold = function(ms) holdUntil = vh.ticks() + ms end,
  heel = function() mode, holdUntil = "follow", 0; heel() end,
  found = function(sum) found = found + sum; vh.store.set("found", found) end,
  carry = function()                               -- never seen in the game: a wallet at its mouth, until it is back at your side
    if not cfg.carry or carried or not alive(dog) then return end
    vh.after(0, function()
      local key, p = vh.find_model("prop_am_wallet_mens_01a"), posOf(dog)
      local e = key and vh.spawn_object(key, p)
      if not e then return end
      carried = e
      n("ENTITY::ATTACH_ENTITY_TO_ENTITY", e, dog, 0, {x = 0, y = 0.55, z = 0.25}, {x = 0, y = 0, z = 0}, false, false, false, false, 2)
      vh.wait(9000)
      letGo()
    end)
  end,
})
P = load(vh.read_file("play.lua"), "=pet-play")()(vh, S, {
  dog = function() return alive(dog) and dog or nil end, mode = function() return mode end, setMode = function(m) mode, foe = m, nil end,
  name = function() return name end, bond = function() return bond end, closer = closer, say = function(text) vh.notify(text) end, cfg = function() return cfg or {} end,
  busy = function() return foe ~= nil or L.hunt() ~= nil or mode ~= "follow" or vh.ticks() < holdUntil end, hold = function(ms) holdUntil = vh.ticks() + ms end,
  heel = function() mode, holdUntil = "follow", 0; if alive(dog) then heel() end end, heeds = function() return L.heeds() end, need = function() return L.need() end, homeNear = function(p, far) return L.homeNear(p, far) end,
})
K = load(vh.read_file("work.lua"), "=pet-work")()(vh, S, {
  dog = function() return alive(dog) and dog or nil end, mode = function() return mode end, setMode = function(m) mode, foe, holdUntil = m, nil, 0 end, name = function() return name end, closer = closer,
  busy = function() return foe ~= nil or L.hunt() ~= nil or mode ~= "follow" and mode ~= "stay" or vh.ticks() < holdUntil end, heeds = function() return L.heeds() end,
  heel = function() mode, holdUntil = "follow", 0; if alive(dog) then heel() end end,
})
vh.every(1000, function() L.step(vh.ticks()); K.step(vh.ticks()); local me = myPed(); if me then P.step(vh.ticks(), alive(dog) and dog or nil, me) end end)
vh.on("with_ask", tellWith)
-- Another mod says that something is coming there (Outbreak): the dog turns to it, growls, and says so. Not while it is busy or far from you.
vh.on("dog_alert", function(_, v)
  local me = myPed()
  if type(v) ~= "table" or not (tonumber(v.x) and tonumber(v.y) and tonumber(v.z)) or not me or not alive(dog) or vh.paused() then return end
  if foe or (mode ~= "follow" and mode ~= "stay") or vh.ticks() < holdUntil or dist(posOf(dog), posOf(me)) > 15 or n("PED::GET_VEHICLE_PED_IS_USING", dog, false) then return end
  if mode == "follow" then holdUntil = vh.ticks() + 3500 end
  n("TASK::CLEAR_PED_TASKS", dog, true, false)
  n("TASK::TASK_TURN_PED_TO_FACE_COORD", dog, {x = v.x, y = v.y, z = v.z}, 1200)
  local mine = dog
  vh.after(1000, function() if dog == mine and alive(dog) and not foe and (mode == "follow" or mode == "stay") then S.pose(dog, "dog_growl") end end)
  if mode == "stay" then vh.after(4000, function() if dog == mine and alive(dog) and mode == "stay" and not foe then n("TASK::TASK_STAND_STILL", dog, -1) end end) end
  vh.emit("dog_alerted", {from = v.from, name = name})
end)
vh.every(10000, function() if dog then tellWith() end end)
vh.on("player_spawned", function() P.stop() end)
vh.on("custody", function(_, v)                    -- prison: until 2026-12-26 the dog was put beside you in the cell, as one that was lost
  if type(v) ~= "table" or (v.on == true) == cell then return end
  cell = v.on == true
  if cell then
    if alive(dog) then local paused = bringPaused; sendHome(); bringPaused, cellHad = paused, true end
  elseif cellHad then cellHad, cellBack, broughtAt = false, true, vh.ticks() - 9000 end      -- six seconds after you are out
end)
-- Come back here took you to where you were, and the dog was with you then: it is there again, also without "Bring my dog along".
vh.on("came_back", function(_, v)
  if type(v) ~= "table" or type(v.with) ~= "table" or alive(dog) or cell then return end
  for _, kind in ipairs(v.with) do if kind == "pet" then cellBack, broughtAt = true, vh.ticks() - 12000 end end      -- three seconds later
end)
vh.on_stop(function()
  K.stop()
  P.stop()
  L.stop()
  letGo()
  if alive(dog) then sendHome() end
end)
local BOND = {{0, "getting to know you"}, {20, "likes you"}, {50, "trusts you"}, {80, "best friends"}}
local page = vh.page("Pet dog")
page:section("Status")
page:status("Your dog", function()
  if not alive(dog) then return name .. (L.hurt() and " is hurt" or " is at home") end
  return name .. (foe and " defends you" or ({follow = " is at your heel", stay = " stays", guard = " goes for your target", fetch = " is off fetching", hunt = " leads you to something", ball = " is after the ball", work = " is at work"})[mode] or "")
end)
page:status("Distance", function() return alive(dog) and string.format(vh.units() == "imperial" and "%d yd" or "%d m", math.floor(dist(posOf(dog), posOf(myPed())) * (vh.units() == "imperial" and 1.0936 or 1))) or "-" end)
page:status("Friendship", function() local r = BOND[1][2]; for _, b in ipairs(BOND) do if bond >= b[1] then r = b[2] end end; return string.format("%d %%, %s", bond, r) end)
page:help("Grows with every minute together and with fetching. The closer you are, the more often your dog finds something.")
page:status("Found for you", function() return "$" .. found end)
page:status("Hunger, thirst, exercise", function() local x = L.need() return string.format("%d %%, %d %%, %d %%", math.floor(x.food), math.floor(x.water), math.floor(x.walk)) end)
page:help("100 % is best. They only run down while it is with you, and they never harm it. Below 25 % it does not always listen: the better your friendship, the more it does.")
page:section("Orders")
page:action("Call my dog", adopt)
page:action("Heel (follow me)", follow)
page:action("Come here", come)
page:action("Stay / follow again", toggleStay)
page:action("Fetch", fetch)
page:help("It runs 25 m the way you face, sniffs around and comes back.")
page:action("Throw the ball", function() P.throw() end)
page:help("In testing. It brings the ball back and drops it before you. The key beside it throws it again.")
page:action("Get my target", sic)
page:help("The person you last aimed at, for 30 seconds.")
page:action("Search", function() L.search() end)
page:help("It takes up a trail and leads you, up to a hundred metres: a wallet, a sealed packet or a missing person. Once in 15 minutes. Again: it gives up.")
page:action("Feed it", L.feed)
page:action("Give it water", L.water)
page:action("Send home", sendHome)
page:section("Your dog")
page:action("At the animal clinic", L.clinic)
page:help("A hurt dog stays at home for a game day. The Animal Hospital makes it well at once for $250. Anywhere else this shows you the way.")
local breedNames = {}
for i, b in ipairs(BREEDS) do breedNames[i] = b[1] end
page:choice("Breed", breedNames, breed, function(i)
  breed = i
  vh.store.set("breed", i)
end)
page:help("A new breed counts from the next call.")
page:action("Give it a name", rename)
cfg = page:settings({
  {id = "guard", label = "Defends me", section = "Settings", default = true, help = "Goes for people who fight you within 25 m, without an order."},
  {id = "ride", label = "Rides in my car", default = true},
  {id = "sniff", label = "Finds lost money when fetching", default = true, help = "$5 to $65, at most every five minutes, through the game's own pay-in."},
  {id = "distance", label = "Keeps this far away", min = 0.5, max = 5, step = 0.5, default = 1, unit = "m"},
  {id = "needs", label = "Hunger, thirst and exercise", default = true, help = "Only while your dog is with you. Off: it always listens."},
  {id = "injury", label = "A hurt dog needs a day or the clinic", default = true, help = "Off: you can call it again at once."},
  {id = "watch", label = "Growls at strangers with a weapon", default = true, help = "Within 22 m, once for each. Not at the police or guards."},
  {id = "home", label = "Watches your home when it is there", default = true, help = "Better Life > Home and sleep hears it: fewer burglars."},
  {id = "carry", label = "Carries what it finds (in testing)", default = false, help = "The wallet hangs at its mouth for a moment. Not seen in the game yet, so it is off."},
  {id = "own", label = "Has its own ways (in testing)", default = false, help = "It runs to the car, sits or sniffs while you stand around, rolls itself dry after the rain, runs from shots until it trusts you, and sleeps when you are at home at night. Not seen in the game yet, so it is off."},
  {id = "bring_along", label = "Bring my dog along after a load too", default = false, was = vh.store.get("bring_along", nil)},
}, function(id) if id == "bring_along" then bringPaused = false end end)
tricks = vh.page("Dog tricks and a cat")
page:link("Tricks, food and a cat", tricks)
page:section("Keys")
page:key("stay", "Stay / follow again", "NUMPAD5", toggleStay)
page:key("call", "Call my dog", nil, adopt)
page:key("fetch", "Fetch", nil, fetch)
page:key("ball", "Throw the ball", nil, function() P.throw() end)
page:key("get", "Get my target", nil, sic)
page:key("search", "Search", nil, function() L.search() end)
page:key("trick", "The trick it knows best", nil, function()
  local best
  for _, t in ipairs(L.list()) do if not best or L.skill(t) > L.skill(best) then best = t end end
  if best then L.trick(best, treat) end
end)
tricksPage()
