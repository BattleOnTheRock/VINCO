-- A tank for what the game gives none: a boat, a plane, a helicopter. The same file lies in My boat and My plane (tests/stage_copies_test.py
-- keeps the copies equal). VINCO (PolyForm Noncommercial 1.0.0), own work. In testing.
--   local F = load(vh.read_file("tank.lua"), "=tank")()(vh, S, say)
--   F.step(tank, e, kind)  once a second while you are at the wheel. tank.fuel is 0 to 1 (missing: full); true: worth saving
--   F.rest()               nobody at the wheel, or it is switched off: an engine that was held off starts again
--   F.price(tank, kind, far), F.words(tank)
-- Empty, a boat drifts at once. A plane or a helicopter is never switched off in the air: it lands first, stands still for five seconds, and
-- only then its engine stays off until there is fuel.
return function(vh, S, say)
  local function n(name, ...) return vh.native(name, ...) end
  local ENGINE = "VEHICLE::SET_VEHICLE_ENGINE_ON"
  local F = {KINDS = {boat = {last = 2400, full = 300, low = "the boat has fuel for a few more minutes. Make for a marina"}, heli = {last = 1800, full = 900, low = "the helicopter has fuel for a few more minutes. Make for an airfield"}, plane = {last = 2700, full = 1200, low = "the plane has fuel for a few more minutes. Make for an airfield"}}, CAN = 0.25}
  local held                                      -- the one whose engine is kept off
  local stood, savedAt, was = 0, -1e9, nil       -- seconds on the ground without moving
  function F.level(tank) return math.max(0, math.min(1, tonumber(tank.fuel) or 1)) end
  function F.words(tank) return F.level(tank) <= 0 and "empty" or math.max(1, math.floor(F.level(tank) * 100 + 0.5)) .. " %" end
  function F.price(tank, kind, far)              -- far: somebody brings a quarter to where it is, for twice the money
    local part = far and F.CAN or 1 - F.level(tank)
    return math.max(1, S.cost(math.ceil(F.KINDS[kind].full * part * (far and 2 or 1))))
  end
  function F.why(tank, far) return F.level(tank) > (far and 0 or 0.98) end      -- there is nothing to fill
  function F.fill(tank, far) tank.fuel = far and math.min(1, F.level(tank) + F.CAN) or 1; F.rest() end
  function F.rest()
    local e = held
    held, stood, was = nil, 0, nil
    if e and S.there(e) then n(ENGINE, e, true, true, false) end
  end
  local function down(e)                         -- surely on the ground or on the water
    if n("ENTITY::IS_ENTITY_IN_AIR", e) == true then return false end
    if (n("ENTITY::GET_ENTITY_SPEED", e) or 9) >= 0.5 then return false end
    return n("ENTITY::IS_ENTITY_IN_WATER", e) == true or (n("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", e, false) or 99) <= 3.5
  end
  function F.step(tank, e, kind)
    local k = F.KINDS[kind]
    if held and held ~= e then F.rest() end
    if was ~= e then was, stood = e, 0 end
    local before = F.level(tank)
    local speed = n("ENTITY::GET_ENTITY_SPEED", e) or 0
    if before > 0 then
      tank.fuel = math.max(0, before - 1 / k.last * (speed < 1 and 0.25 or 1))
      if before > 0.1 and tank.fuel <= 0.1 then say(k.low) end
      if tank.fuel <= 0 then say(kind == "boat" and "the tank is empty. The boat drifts" or "the tank is empty. Land now: once it stands it does not start again without fuel") end
    end
    if tank.fuel <= 0 then
      stood = down(e) and stood + 1 or 0
      if kind == "boat" or held == e or stood >= 5 then
        if kind == "boat" or down(e) then n(ENGINE, e, false, true, true) held = e
        elseif held then F.rest() end            -- something lifted it: never off in the air
      end
    end
    local now = vh.ticks()
    if tank.fuel <= 0 and before > 0 or now - savedAt > 10000 then savedAt = now return true end
    return false
  end
  return F
end
