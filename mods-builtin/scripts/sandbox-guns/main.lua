-- Sandbox guns: ragdoll, freeze and gravity gun. Built-in mod of VINCO (MIT), off until you switch it on in
-- MODS > Built-in; experimental (in testing). A mod, not a menu row, so it can be switched off if it misbehaves.
-- The target is the menu's aim target (vh.aimed_entity); throws go through the menu's Shockwave path (vh.throw),
-- which never touches you, your car, the other character or your bodyguards. Idea after Riptide's sandbox guns (MIT).

local GUNS = {"Off", "Ragdoll gun", "Freeze gun", "Gravity gun"}
local cfg = vh.store.get("cfg", {gun = 1, power = 2})
local POWER = {20, 35, 55}
local function save() vh.store.set("cfg", cfg) end
local function n(name, ...) return vh.native(name, ...) end

local frozen = {}        -- entities the freeze gun holds, in order
local held, heldPed = nil, false
local lastShot = 0

local function camDir()
  local r = n("CAM::GET_GAMEPLAY_CAM_ROT", 2)
  local p, y = math.rad(r.x), math.rad(r.z)
  return {x = -math.sin(y) * math.cos(p), y = math.cos(y) * math.cos(p), z = math.sin(p)}
end

local function release(e)
  if e and n("ENTITY::DOES_ENTITY_EXIST", e) then n("ENTITY::FREEZE_ENTITY_POSITION", e, false) end
end

local function toggleFreeze(e)
  for i, f in ipairs(frozen) do
    if f == e then release(e); table.remove(frozen, i); vh.notify("Freeze gun: let go"); return end
  end
  if #frozen >= 32 then release(table.remove(frozen, 1)) end
  n("ENTITY::FREEZE_ENTITY_POSITION", e, true)
  frozen[#frozen + 1] = e
  vh.log("freeze gun: holding " .. #frozen)
end

local function dropHeld()
  held, heldPed = nil, false
end

-- Gravity gun: numpad . grabs what you aim at, numpad . again throws it where you look.
vh.hotkey("DECIMAL", function()
  if GUNS[cfg.gun] ~= "Gravity gun" then return end
  if held then
    local d = camDir()
    local v = POWER[cfg.power] or 35
    local ok = vh.throw(held, d.x * v, d.y * v, d.z * v + 2)
    vh.log("gravity gun: thrown " .. tostring(ok))
    dropHeld()
    return
  end
  local e = vh.aimed_entity(500)
  if not e then vh.notify("Gravity gun: aim at a person, car or thing first"); return end
  if not vh.throw(e, 0, 0, 1) then vh.notify("Gravity gun: that one can't be grabbed"); return end
  held, heldPed = e, n("ENTITY::IS_ENTITY_A_PED", e)
  vh.log("gravity gun: grabbed a " .. (heldPed and "person" or "vehicle or thing"))
end)

local nextPull = 0
vh.on_frame(function()
  local gun = GUNS[cfg.gun]
  if gun == "Off" then return end
  local me = n("PLAYER::PLAYER_PED_ID")
  if not me then return end
  if gun == "Gravity gun" then
    if not held then return end
    if not n("ENTITY::DOES_ENTITY_EXIST", held) then dropHeld(); return end
    local now = vh.ticks()
    if heldPed and now < nextPull then return end       -- people: a pull every 150 ms (each one knocks them over)
    nextPull = now + 150
    local c, d, at = n("CAM::GET_GAMEPLAY_CAM_COORD"), camDir(), n("ENTITY::GET_ENTITY_COORDS", held, false)
    local tx, ty, tz = c.x + d.x * 7, c.y + d.y * 7, c.z + d.z * 7 + 0.5
    local vx, vy, vz = (tx - at.x) * 6, (ty - at.y) * 6, (tz - at.z) * 6
    local s = math.sqrt(vx * vx + vy * vy + vz * vz)
    if s > 30 then vx, vy, vz = vx * 30 / s, vy * 30 / s, vz * 30 / s end
    if not vh.throw(held, vx, vy, vz) then dropHeld() end
    return
  end
  if not n("PED::IS_PED_SHOOTING", me) then return end
  local now = vh.ticks()
  if now - lastShot < 120 then return end
  local e = vh.aimed_entity(300)
  if not e then return end
  lastShot = now
  if gun == "Ragdoll gun" then
    if n("ENTITY::IS_ENTITY_A_PED", e) then
      local d = camDir()
      vh.throw(e, d.x * 4, d.y * 4, 1.5)
    end
  elseif gun == "Freeze gun" then
    toggleFreeze(e)
  end
end)

local page = vh.page("Sandbox guns")
page:info("Experimental (in testing). Switch the mod off in MODS > Built-in if anything misbehaves.")
page:choice("Gun", GUNS, cfg.gun, function(i)
  cfg.gun = i; save()
  if GUNS[i] ~= "Gravity gun" then dropHeld() end
  vh.notify(GUNS[i] == "Gravity gun" and "Gravity gun: aim and press numpad . to grab, again to throw" or GUNS[i])
end)
page:choice("Throw power (gravity gun)", {"Soft", "Strong", "Very strong"}, cfg.power, function(i) cfg.power = i; save() end)
page:action("Let go of everything frozen", function()
  for _, e in ipairs(frozen) do release(e) end
  vh.notify("Freeze gun: let go of " .. #frozen); frozen = {}
end)
page:info("Ragdoll gun: people you shoot fall over. Freeze gun: what you shoot stops; shoot it again to let it go.")
page:info("Never you, your car, the other character or your bodyguards (the menu's Shockwave rules).")
