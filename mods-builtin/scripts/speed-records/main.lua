-- Speed records: your best top speed, 0-100 kph (0-60 mph) time and longest jump, kept per vehicle model and overall. A short
-- note when you beat one. Read-only: nothing in the game changes. Built-in mod of VINCO (MIT), off until you switch it
-- on in MODS > Built-in. Idea after VISE's speed_trap and vehicle_telemetry examples (MIT). Untested in game.

local best = vh.store.get("best", {top = 0, sprint = 0, air = 0})
local perModel = vh.store.get("models", {})
local run = {}      -- {car, model, startAt, inAirAt, airFrom}
local nextTick = 0

local function n(name, ...) return vh.native(name, ...) end
local function kmh(car) return n("ENTITY::GET_ENTITY_SPEED", car) * 3.6 end
-- Units as the menu shows them (vh.units, since 2026-12-20; older builds: metric).
local function imperial() return vh.has("units") and vh.units() == "imperial" end
-- Speeds are kept in kph and shown in the menu's units; the sprint is 0-100 kph or 0-60 mph, each its own record.
local function speedText(k) return imperial() and string.format("%d mph", math.floor(k * 0.621371 + 0.5)) or string.format("%d kph", k) end
local function sprint() return imperial() and {to = 96.5606, key = "sprint60", label = "0-60 mph"} or {to = 100, key = "sprint", label = "0-100 kph"} end
best.sprint60 = best.sprint60 or 0
local function save() vh.store.set("best", best); vh.store.set("models", perModel) end
local function nameOf(model) return (vh.model_name(model)) or "this vehicle" end

local function record(kind, value, better, fmt, show)
  local key = tostring(run.model)
  perModel[key] = perModel[key] or {}
  local m = perModel[key]
  if not m[kind] or better(value, m[kind]) then
    m[kind] = value
    local overall = best[kind] == 0 or better(value, best[kind])
    if overall then best[kind] = value end
    save()
    vh.notify(string.format("Record%s: " .. fmt .. " (%s)", overall and " (overall)" or "", show and show(value) or value, nameOf(run.model)))
  end
end
local higher = function(a, b) return a > b end
local lower = function(a, b) return a < b end

vh.on_frame(function()
  local now = vh.ticks()
  if now < nextTick then return end
  nextTick = now + 100
  local me = n("PLAYER::PLAYER_PED_ID")
  local car = me and n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  if not car then run = {}; return end
  if run.car ~= car then run = {car = car, model = vh.model_key(car), top = 0} end
  local v = kmh(car)
  if v > run.top + 0.5 then run.top = v elseif run.top > 30 and v < run.top - 10 then
    record("top", math.floor(run.top), higher, "top speed %s", speedText); run.top = v
  end
  -- the sprint: from standing (below 2 kph) to 100 kph, or 60 mph
  local s = sprint()
  if v < 2 then run.startAt = now elseif run.startAt and v >= s.to then
    record(s.key, (now - run.startAt) / 1000, lower, s.label .. " in %.1f s"); run.startAt = nil
  end
  -- airtime: all wheels off the ground
  if n("ENTITY::IS_ENTITY_IN_AIR", car) then
    run.airFrom = run.airFrom or now
  elseif run.airFrom then
    local t = (now - run.airFrom) / 1000
    run.airFrom = nil
    if t >= 1.0 then record("air", t, higher, "jump %.1f s in the air") end
  end
end)

local page = vh.page("Speed records")
page:action("Show my records", function()
  local s = sprint()
  vh.notify(string.format("Records: top %s, %s in %s, longest jump %.1f s", speedText(best.top), s.label,
    (best[s.key] or 0) > 0 and string.format("%.1f s", best[s.key]) or "-", best.air))
end)
page:action("Records of this vehicle", function()
  local me = n("PLAYER::PLAYER_PED_ID")
  local car = me and n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  if not car then return vh.notify("Speed records: get into a vehicle first") end
  local m = perModel[tostring(vh.model_key(car))] or {}
  local s = sprint()
  vh.notify(string.format("%s: top %s, %s %s s, jump %s s", nameOf(vh.model_key(car)), m.top and speedText(m.top) or "-",
    s.label, m[s.key] and string.format("%.1f", m[s.key]) or "-", m.air and string.format("%.1f", m.air) or "-"))
end)
page:action("Forget all records", function()
  best = {top = 0, sprint = 0, sprint60 = 0, air = 0}; perModel = {}; save(); vh.notify("Speed records: all forgotten")
end)
page:info("Top speed counts when you slow down by 10 kph; 0-100 kph (0-60 mph) from a standstill; jumps from 1 s in the air.")
