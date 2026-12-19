-- Speed records: your best top speed, 0-100 km/h time and longest jump, kept per vehicle model and overall. A short
-- note when you beat one. Read-only: nothing in the game changes. Built-in mod of VINCO (MIT), off until you switch it
-- on in MODS > Built-in. Idea after VISE's speed_trap and vehicle_telemetry examples (MIT). Untested in game.

local best = vh.store.get("best", {top = 0, sprint = 0, air = 0})
local perModel = vh.store.get("models", {})
local run = {}      -- {car, model, startAt, inAirAt, airFrom}
local nextTick = 0

local function n(name, ...) return vh.native(name, ...) end
local function kmh(car) return n("ENTITY::GET_ENTITY_SPEED", car) * 3.6 end
local function save() vh.store.set("best", best); vh.store.set("models", perModel) end
local function nameOf(model) return (vh.model_name(model)) or "this vehicle" end

local function record(kind, value, better, fmt)
  local key = tostring(run.model)
  perModel[key] = perModel[key] or {}
  local m = perModel[key]
  if not m[kind] or better(value, m[kind]) then
    m[kind] = value
    local overall = best[kind] == 0 or better(value, best[kind])
    if overall then best[kind] = value end
    save()
    vh.notify(string.format("Record%s: " .. fmt .. " (%s)", overall and " (overall)" or "", value, nameOf(run.model)))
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
    record("top", math.floor(run.top), higher, "top speed %d km/h"); run.top = v
  end
  -- 0-100: from standing (below 2 km/h) to 100 km/h
  if v < 2 then run.startAt = now elseif run.startAt and v >= 100 then
    record("sprint", (now - run.startAt) / 1000, lower, "0-100 km/h in %.1f s"); run.startAt = nil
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
  vh.notify(string.format("Records: top %d km/h, 0-100 in %s, longest jump %.1f s", best.top,
    best.sprint > 0 and string.format("%.1f s", best.sprint) or "-", best.air))
end)
page:action("Records of this vehicle", function()
  local me = n("PLAYER::PLAYER_PED_ID")
  local car = me and n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  if not car then return vh.notify("Speed records: get into a vehicle first") end
  local m = perModel[tostring(vh.model_key(car))] or {}
  vh.notify(string.format("%s: top %s km/h, 0-100 %s s, jump %s s", nameOf(vh.model_key(car)), tostring(m.top or "-"),
    m.sprint and string.format("%.1f", m.sprint) or "-", m.air and string.format("%.1f", m.air) or "-"))
end)
page:action("Forget all records", function()
  best = {top = 0, sprint = 0, air = 0}; perModel = {}; save(); vh.notify("Speed records: all forgotten")
end)
page:info("Top speed counts when you slow down by 10 km/h; 0-100 from a standstill; jumps from 1 s in the air.")
