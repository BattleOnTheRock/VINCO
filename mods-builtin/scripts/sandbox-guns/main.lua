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

local setGun             -- set with the page
local tasks              -- tasks.lua: three small tasks with a best mark, and what "Everything back" puts back
-- Where you look, as a direction of length 1. The game answers in radians: x is the pitch (growing upwards), z the heading
-- (0 is north, growing to the left).
local function ahead()
  local turn = n("CAM::GET_GAMEPLAY_CAM_ROT", 2)
  local flat = math.cos(turn.x)
  return {x = -math.sin(turn.z) * flat, y = math.cos(turn.z) * flat, z = math.sin(turn.x)}
end

local function release(e)
  if not e or not n("ENTITY::DOES_ENTITY_EXIST", e) then return end
  n("ENTITY::FREEZE_ENTITY_POSITION", e, false)
  if n("ENTITY::IS_ENTITY_A_PED", e) and not n("ENTITY::IS_ENTITY_DEAD", e) then
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", e, false)
    n("TASK::CLEAR_PED_TASKS", e, false, false)
  end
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
  if #frozen >= 32 then release(table.remove(frozen, 1)) end
  if n("ENTITY::IS_ENTITY_A_PED", e) then   -- people stop what they do and stay standing
    if ours(e) then vh.notify("Freeze gun: that one can't be stopped"); return end
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", e, true)
    n("TASK::CLEAR_PED_TASKS", e, false, false)
    n("TASK::TASK_STAND_STILL", e, -1)
  elseif not vh.throw(e, 0, 0, 0.1) then    -- cars and things: the Shockwave rules (never yours)
    vh.notify("Freeze gun: that one can't be stopped"); return
  end
  n("ENTITY::FREEZE_ENTITY_POSITION", e, true)
  frozen[#frozen + 1] = e
  vh.log("freeze gun: holding " .. #frozen)
end

local function ragdoll(e)
  if not n("ENTITY::IS_ENTITY_A_PED", e) then vh.notify("Ragdoll gun: people only"); return end
  local d = ahead()
  vh.log("ragdoll gun: " .. tostring(vh.throw(e, d.x * cfg.push, d.y * cfg.push, 1 + cfg.push / 4)))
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
  if not vh.throw(e, 0, 0, 0.1) then                           -- the smallest push tells whether the menu lets it go
    vh.log("gravity gun: refused, not one for the hand")
    return false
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
  local ok = vh.throw(e, d.x * cfg.power, d.y * cfg.power, d.z * cfg.power + LIFT)
  if ok and tasks then tasks.thrown(e) end
  vh.log(ok and string.format("gravity gun: thrown with %d m/s", math.floor(cfg.power)) or "gravity gun: not thrown, the menu keeps it")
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
  if not vh.throw(e, approach(n("ENTITY::GET_ENTITY_COORDS", e, true), there, seconds)) then
    hand.empty()
    vh.log("gravity gun: let go, the menu keeps it from now on")
  end
end

local function use()     -- the key
  local gun = GUNS[cfg.gun]
  if gun == "Off" then return vh.notify("Sandbox guns: choose a gun on the mod's page first") end
  local heavy = gun == "Gravity gun"
  if heavy and hand.holds() then return hand.throw() end
  local e = target(500)
  if not e then
    vh.notify(gun .. ": aim at a person or car first")
  elseif heavy then
    if not hand.take(e) then vh.notify("Gravity gun: that one can't be grabbed") end
  elseif gun == "Freeze gun" then toggleFreeze(e)
  else ragdoll(e) end
end
local function nextGun()
  local i = cfg.gun % #GUNS + 1
  setGun(i)
end

vh.on_frame(function()
  local gun = GUNS[cfg.gun]
  if gun == "Off" then return end
  local me = n("PLAYER::PLAYER_PED_ID")
  if not me then return end
  if gun == "Gravity gun" then return hand.carry(vh.ticks()) end
  if not n("PED::IS_PED_SHOOTING", me) then return end
  local now = vh.ticks()
  if now - lastShot < 120 then return end
  local e = target(300)
  if not e then return end
  lastShot = now
  if gun == "Ragdoll gun" then
    if n("ENTITY::IS_ENTITY_A_PED", e) then ragdoll(e) end
  elseif gun == "Freeze gun" then
    toggleFreeze(e)
  end
end)

vh.on_stop(function()   -- switched off: nobody stays frozen
  for _, e in ipairs(frozen) do release(e) end
  frozen = {}
end)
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
