-- Sandbox guns: ragdoll, freeze and gravity gun. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in
-- MODS > Library; experimental (in testing). A mod, not a menu row, so it can be switched off if it misbehaves.
-- The target is the menu's aim target (vh.aimed_entity); throws go through the menu's Shockwave path (vh.throw),
-- which never touches you, your car, the other character or your bodyguards.

local GUNS = {"Off", "Ragdoll gun", "Freeze gun", "Gravity gun"}
local old = vh.store.get("cfg", {})
local cfg                -- the page's settings
local function n(name, ...) return vh.native(name, ...) end

local frozen = {}        -- entities the freeze gun holds, in order
local lastShot = 0

-- A mission: nothing of it works, and what it holds is let go. Asked twice a second at most.
local storyAt, storyIs = -1e9, false
local function story()
  local now = vh.ticks()
  if now - storyAt >= 500 then storyAt, storyIs = now, vh.has("mission") and vh.mission() == true end
  return storyIs
end
-- Somebody of the story, a mission or an event, and the car they drive: left alone. The menu's throw spares only you, your car, the
-- other character and bodyguards.
local function needed(e)
  for _, f in ipairs(frozen) do if f == e then return false end end      -- one we hold: the menu calls them one of the story as long as we do
  local who = e
  if not n("ENTITY::IS_ENTITY_A_PED", e) then who = n("ENTITY::IS_ENTITY_A_VEHICLE", e) and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", e, -1) or nil end
  return who ~= nil and who ~= 0 and vh.has("story_person") and vh.story_person(who) == true
end

local setGun             -- set with the page
local tasks              -- tasks.lua: three small tasks with a best mark, and what "Everything back" puts back
-- Where you look, as a direction of length 1. The game answers in radians: x is the pitch (growing upwards), z the heading
-- (0 is north, growing to the left).
local function ahead()
  local turn = n("CAM::GET_GAMEPLAY_CAM_ROT", 2)
  local flat = math.cos(turn.x)
  return {x = -math.sin(turn.z) * flat, y = math.cos(turn.z) * flat, z = math.sin(turn.x)}
end

local NEEDS = "Sandbox guns: not this one, the story needs them"
local function letLoose(e)
  if not e or not n("ENTITY::DOES_ENTITY_EXIST", e) then return end
  n("ENTITY::FREEZE_ENTITY_POSITION", e, false)
  if n("ENTITY::IS_ENTITY_A_PED", e) and not n("ENTITY::IS_ENTITY_DEAD", e) then
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", e, false)
    n("TASK::CLEAR_PED_TASKS", e, false, false)
  end
end
local function release(e)                        -- it moves again and is the game's own; also said of what is gone: the menu holds 64 for a mod and no more
  letLoose(e)
  if e then vh.release(e) end
end

-- What you aim at; the driver or a passenger stands for the car.
local function target(within)
  local e = vh.aimed_entity(within)
  if e and n("ENTITY::IS_ENTITY_A_PED", e) then
    local car = n("PED::GET_VEHICLE_PED_IS_USING", e, false)
    if car then return car end
  end
  return e
end

local function ours(e)   -- you, the other character and whoever is on your side (bodyguards): never frozen
  local side = n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", e)
  return n("PED::IS_PED_A_PLAYER", e) or e == n("PLAYER::VI_GET_SECONDARY_PLAYER_PED") or
         side ~= 0 and side == n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", n("PLAYER::PLAYER_PED_ID"))
end
local function toggleFreeze(e)
  for i, f in ipairs(frozen) do
    if f == e then release(e); table.remove(frozen, i); vh.notify("Freeze gun: let go"); return end
  end
  local person = n("ENTITY::IS_ENTITY_A_PED", e)
  if person and ours(e) then return vh.notify("Freeze gun: that one can't be stopped") end
  if not person then                        -- cars and things: the Shockwave rules (never yours)
    local ok, why = vh.throw(e, 0, 0, 0.1)
    if not ok then return vh.notify(why == "story" and NEEDS or "Freeze gun: that one can't be stopped") end
  end
  -- The game does not clear away what stands frozen. A no: the story keeps its own, and nobody whom a mission or another mod leads is stopped.
  -- A car somebody else holds already (one of the menu, for example) is frozen as before, and so is what there is no room for.
  local held, why = vh.adopt(e)
  if not held then
    vh.log("freeze gun: not held: " .. tostring(why))
    if why == "story" then return vh.notify(NEEDS) end
    if why == "gone" then return vh.notify("Freeze gun: aim at a person or car first") end
    if why == "you" or person and (why == "mission" or why == "taken") then return vh.notify("Freeze gun: that one can't be stopped") end
  end
  if #frozen >= 32 then release(table.remove(frozen, 1)) end
  if person then                            -- people stop what they do and stay standing
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", e, true)
    n("TASK::CLEAR_PED_TASKS", e, false, false)
    n("TASK::TASK_STAND_STILL", e, -1)
  end
  n("ENTITY::FREEZE_ENTITY_POSITION", e, true)
  frozen[#frozen + 1] = e
  vh.log("freeze gun: holding " .. #frozen)
end

local function ragdoll(e, asked)            -- asked: with the key, which says why not
  if not n("ENTITY::IS_ENTITY_A_PED", e) then vh.notify("Ragdoll gun: people only"); return end
  local d = ahead()
  local ok, why = vh.throw(e, d.x * cfg.push, d.y * cfg.push, 1 + cfg.push / 4)
  vh.log("ragdoll gun: " .. tostring(ok) .. (why and ", " .. tostring(why) or ""))
  if asked and why == "story" then vh.notify(NEEDS) end
end

-- The gravity gun. Its key takes what you aim at into the hand, the same key again throws it where you look. While it is in the
-- hand it is carried by its speed alone (vh.throw), so the menu's rules hold at every step: one refusal and the hand is empty.
local ARRIVE = 0.5       -- seconds: by then 19 parts of 20 of the way are done
local FASTEST = 30       -- m/s, while it is carried
local STEP = 40          -- ms from one push to the next at least: 25 a second
local ABOVE = 0.5        -- metres over the line of sight, so that you see past it
local LIFT = 1.5         -- m/s upwards in a throw; with the longest one (75 m/s) still within the 80 m/s of vh.throw

-- The speed that brings something from one place to another, when it keeps that speed for so many seconds. It does the same share of
-- the way in the same time, however long a frame takes, and never more than the way: it slows down as it comes and does not swing past.
local function approach(from, to, seconds)
  local x, y, z = to.x - from.x, to.y - from.y, to.z - from.z
  local way = math.sqrt(x * x + y * y + z * z)
  if way < 0.001 or seconds <= 0 then return 0, 0, 0 end
  local speed = math.min(way * (1 - 0.05 ^ (seconds / ARRIVE)) / seconds, FASTEST)
  return x / way * speed, y / way * speed, z / way * speed
end

local hand = {thing = nil, person = false, pushed = 0}         -- pushed: when it got its last speed
function hand.empty() hand.thing, hand.person = nil, false end
function hand.holds()                                          -- what is in the hand; the game may have taken it away
  if hand.thing and not n("ENTITY::DOES_ENTITY_EXIST", hand.thing) then hand.empty() end
  return hand.thing
end
function hand.take(e)
  local ok, why = vh.throw(e, 0, 0, 0.1)                       -- the smallest push tells whether the menu lets it go
  if not ok then
    vh.log("gravity gun: refused, not one for the hand: " .. tostring(why))
    return false, why
  end
  for i, f in ipairs(frozen) do if f == e then release(table.remove(frozen, i)) break end end      -- held fast it could not follow
  if tasks then tasks.taken(e) end
  hand.thing, hand.person, hand.pushed = e, n("ENTITY::IS_ENTITY_A_PED", e), vh.ticks()
  vh.log("gravity gun: in the hand now: " .. (hand.person and "a person" or "a vehicle"))
  return true
end
function hand.throw()
  local e, d = hand.thing, ahead()
  hand.empty()
  local ok, why = vh.throw(e, d.x * cfg.power, d.y * cfg.power, d.z * cfg.power + LIFT)
  if ok and tasks then tasks.thrown(e) end
  vh.log(ok and string.format("gravity gun: thrown with %d m/s", math.floor(cfg.power)) or "gravity gun: not thrown, the menu keeps it: " .. tostring(why))
  if why == "story" then vh.notify(NEEDS) end
end
function hand.putDown()
  local e = hand.holds()
  if not e then return end
  hand.empty()
  vh.throw(e, 0, 0, 0.1)
  vh.log("gravity gun: put down")
  vh.notify("Gravity gun: put down")
end
function hand.carry(now)                                       -- every frame while the gravity gun is chosen
  local e = hand.holds()
  if not e or now - hand.pushed < STEP then return end
  local seconds = math.min(now - hand.pushed, 200) / 1000      -- as long as the last push had to last, this one will, too
  hand.pushed = now
  local eye, d = n("CAM::GET_GAMEPLAY_CAM_COORD"), ahead()
  local there = {x = eye.x + d.x * cfg.hold, y = eye.y + d.y * cfg.hold, z = eye.z + d.z * cfg.hold + ABOVE}
  local ok, why = vh.throw(e, approach(n("ENTITY::GET_ENTITY_COORDS", e, true), there, seconds))
  if not ok then
    hand.empty()
    vh.log("gravity gun: let go, the menu keeps it from now on: " .. tostring(why))
  end
end

local function letAll()  -- nobody stays frozen, the hand is empty; nothing is said
  for _, e in ipairs(frozen) do release(e) end
  frozen = {}
  hand.empty()
end
local usedAt = -1e9      -- the last time one of them did something
local function use()     -- the key
  local gun = GUNS[cfg.gun]
  if gun == "Off" then return vh.notify("Sandbox guns: choose a gun on the mod's page first") end
  if story() then return vh.notify("Sandbox guns: not during a mission") end
  usedAt = vh.ticks()
  local heavy = gun == "Gravity gun"
  if heavy and hand.holds() then return hand.throw() end
  local e = target(500)
  if not e then
    vh.notify(gun .. ": aim at a person or car first")
  elseif needed(e) then vh.notify(NEEDS)
  elseif heavy then
    local ok, why = hand.take(e)
    if not ok then vh.notify(why == "story" and NEEDS or "Gravity gun: that one can't be grabbed") end
  elseif gun == "Freeze gun" then toggleFreeze(e)
  else ragdoll(e, true) end
end
local function nextGun()
  local i = cfg.gun % #GUNS + 1
  setGun(i)
end

vh.on_frame(function()
  local gun = GUNS[cfg.gun]
  if gun == "Off" then return end
  local me = n("PLAYER::PLAYER_PED_ID")
  if not me or story() then return end
  if gun == "Gravity gun" then return hand.carry(vh.ticks()) end
  if not n("PED::IS_PED_SHOOTING", me) then return end
  local now = vh.ticks()
  if now - lastShot < 120 then return end
  local e = target(300)
  if not e or needed(e) then return end
  lastShot, usedAt = now, now
  if gun == "Ragdoll gun" then
    if n("ENTITY::IS_ENTITY_A_PED", e) then ragdoll(e) end
  elseif gun == "Freeze gun" then
    toggleFreeze(e)
  end
end)

-- A toy in the hand needs no gun permit: while you aim with it, hold something, and 20 seconds after. Only chosen it changes nothing.
-- Gun permits can be set to strict ("gun_law", every ten seconds): then a toy that is only aimed is a gun that is aimed, and frees
-- nobody; one in use stays a toy. 30 seconds without a word, or its last word (off), and nobody keeps that law.
local strictAt = -1e9
vh.on("gun_law", function(_, v) strictAt = type(v) == "table" and v.mode == "strict" and v.off ~= true and vh.ticks() or -1e9 end)
vh.every(3000, function()
  if story() then if #frozen > 0 or hand.thing then letAll() vh.log("sandbox guns: a mission, everything is let go") end return end
  for i = #frozen, 1, -1 do if not n("ENTITY::DOES_ENTITY_EXIST", frozen[i]) then release(table.remove(frozen, i)) end end      -- the game took it away
  if GUNS[cfg.gun] == "Off" then return end
  local strict = vh.ticks() - strictAt < 30000
  if hand.holds() or vh.ticks() - usedAt < 20000 or not strict and n("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX")) then vh.emit("guns_free", {from = "sandbox-guns"}) end
end)
-- Alive again or a load: whoever is still there is let go, and the list is empty. Its entries would name other people after a load.
vh.on("player_spawned", letAll)
vh.on("player_died", function()                  -- nothing floats in front of somebody who is dead
  local e = hand.holds()
  if e then hand.empty() vh.throw(e, 0, 0, 0.1) end
end)
vh.on_stop(function() letAll() end)   -- switched off: nobody stays frozen
local code = vh.read_file and vh.read_file("tasks.lua")
if code then tasks = load(code, "=tasks")()(vh, {holds = function() return hand.holds(), hand.person end}) end
local page = vh.page("Sandbox guns")
page:section("Status")
page:status("Gun", function() return GUNS[cfg.gun] end)
page:status("Holding", function() return hand.thing and (hand.person and "A person" or "A vehicle") or "nothing" end)
page:status("Frozen", function() return #frozen end)
page:section("Use")
page:action("Let go of everything frozen", function()
  for _, e in ipairs(frozen) do release(e) end
  vh.notify("Freeze gun: let go of " .. #frozen); frozen = {}
end)
page:action("Put down what I hold", hand.putDown)
if tasks then
  page:action("Everything back", function()                    -- to where it stood before the gravity gun took it
    tasks.finish(true)
    hand.putDown()
    for _, e in ipairs(frozen) do release(e) end
    frozen = {}
    vh.notify("Sandbox guns: put back " .. tasks.back())
  end)
  page:section("Small tasks")
  page:action("Into the circle", function() tasks.start("circle") end)
  page:action("Floating", function() tasks.start("float") end)
  page:action("Stacking", function() tasks.start("stack") end)
  page:action("End the task", function() if tasks.running() then tasks.finish() else vh.notify("Sandbox guns: no task is running") end end)
  page:status("Farthest circle", function() return tasks.bestText("circle") end)
  page:status("Longest float", function() return tasks.bestText("float") end)
  page:status("Highest stack", function() return tasks.bestText("stack") end)
  page:help("All three need the gravity gun. There is nothing to win but the best mark.")
end
local gunRow
cfg, gunRow = nil, nil
page:section("Settings")
cfg = {gun = vh.store.get("cfg.gun", old.gun or 1)}
if math.type(cfg.gun) ~= "integer" or not GUNS[cfg.gun] then cfg.gun = 1 end
setGun = function(i)
  cfg.gun = i
  vh.store.set("cfg.gun", i)
  page:set(gunRow, i)
  if GUNS[i] ~= "Gravity gun" then hand.empty() end
  vh.notify(i == 1 and "Sandbox guns: off" or i == 4 and "Gravity gun: aim, the key grabs, again throws" or GUNS[i] .. ": aim, then shoot or press the key")
end
gunRow = page:choice("Gun", GUNS, cfg.gun, function(i) setGun(i) end)
page:help("Aim with a weapon, then press the key. Ragdoll and freeze also work with a shot; freeze again lets go.")
local gun = cfg.gun
cfg = page:settings({
  {id = "power", label = "Throw power", min = 5, max = 75, step = 5, default = 35, was = ({20, 35, 55})[old.power], unit = "m/s"},
  {id = "hold", label = "Holds things this far away", min = 4, max = 20, step = 1, default = 7, unit = "m"},
  {id = "push", label = "Push of the ragdoll gun", min = 0, max = 30, step = 2, default = 6},
})
cfg.gun = gun
page:section("Keys")
page:key("use", "Use the gun", "DECIMAL", use)
page:key("next", "Next gun", nil, nextGun)
page:key("down", "Put down gently", nil, hand.putDown)
page:info("Never you, your car, the other character or your bodyguards (the menu's Shockwave rules). Experimental: switch the mod off if anything misbehaves.")
