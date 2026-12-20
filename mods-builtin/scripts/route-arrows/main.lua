-- Route arrows: the game's GPS route as glowing 3D arrows on the road ahead, the next turn brighter. Built-in mod of
-- VINCO (MIT), off until you switch it on in MODS > Built-in; off, it costs nothing. In testing.
-- The route comes from the menu (vh.gps_route: the navigation's copy of the game's GPS route, points on the ground
-- every 8 m, kept in place along the road). vh.draw_arrow3d (since 2026-12-20) draws each as a solid body in
-- perspective; on an older menu the flat arrows of vh.world_to_screen + vh.draw_arrow stand in.
-- At most 25 arrows; a waypoint must be set, nothing runs without one.

local REACH = {80, 140, 200}
local COLORS = {"mint", "blue", "amber", "pink", "white"}
local SIZE = {0.75, 1.0, 1.3}
local cfg = vh.store.get("cfg", {mode = 1, reach = 2, onFoot = false})
cfg.look = cfg.look or 1      -- 1 chevrons, 2 arrows
cfg.size = cfg.size or 2
-- 2026-12-20: flat on the road is the default (floating stays a choice); older saved settings switch to flat once
if (cfg.v or 1) < 2 then cfg.hover = false; cfg.v = 2; vh.store.set("cfg", cfg) end
cfg.light = cfg.light or false
-- 2026-12-20 (0.8.1): size, height and reach as sliders; bigger, taller arrows by default (flat ones were hard to see)
if (cfg.v or 1) < 3 then
  cfg.sizePct = math.max(120, math.floor((SIZE[cfg.size] or 1) * 100 + 0.5))
  cfg.heightPct = 250
  cfg.reachM = REACH[cfg.reach] or 140
  cfg.lead = 0
  cfg.v = 3
  vh.store.set("cfg", cfg)
end
local function save() vh.store.set("cfg", cfg) end

local STEP = 10
local probed = false
local has3d = vh.has("draw_arrow3d")

local function n(name, ...) return vh.native(name, ...) end

-- Shown near a turn: points within 32 m before it and 16 m after it.
local function nearTurn(pts, i)
  for j = math.max(1, i - 2), math.min(#pts, i + 4) do
    if pts[j].turn and pts[i].d >= pts[j].d - 32 and pts[i].d <= pts[j].d + 16 then return true end
  end
  return false
end

local function flat(p, reach)  -- the flat arrow of older menus
  local z = p.z + 0.35
  local sx, sy = vh.world_to_screen(p.x, p.y, z)
  if not sx then return false end
  local h = math.rad(p.h)  -- the game's heading: 0 north, growing to the left
  local tx, ty = vh.world_to_screen(p.x - math.sin(h) * 3, p.y + math.cos(h) * 3, z)
  if not tx then return false end
  local angle = math.deg(math.atan((tx - sx) * 16 / 9, -(ty - sy)))
  local size = 0.075 * math.max(0.18, math.min(1, 10 / p.d))
  local fade = math.max(0.15, 1 - (p.d / reach) ^ 1.5)
  if p.turn then size = size * 1.35; fade = 1 end
  vh.draw_arrow(sx, sy, size * 1.5, angle, fade * (p.turn and 0.45 or 0.28))
  vh.draw_arrow(sx, sy, size, angle, fade)
  return true
end

vh.on_frame(function()
  local me = n("PLAYER::PLAYER_PED_ID")
  if not me then return end
  local car = n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  if not car and not cfg.onFoot then return end
  local reach = cfg.reachM or 140
  local pts = vh.gps_route(reach, STEP)
  if not pts then return end
  if not probed and pts[1] then
    probed = true
    vh.log(string.format("probe: %d route points, the first %.1f m ahead; %s", #pts, pts[1].d, has3d and "3D arrows" or "flat arrows"))
  end
  local shown, lights = 0, 0
  for i, p in ipairs(pts) do
    if shown >= 25 then break end
    -- not right under the car or the player, and only near turns when asked
    if p.d > 7 and (cfg.mode == 1 or nearTurn(pts, i)) then
      if has3d then
        local prev, nxt = pts[i - 1] or p, pts[i + 1] or p
        local run = math.max(1, nxt.d - prev.d)
        local pitch = math.deg(math.atan(nxt.z - prev.z, run))
        local fade = math.max(0.2, 1 - (p.d / reach) ^ 2)
        local light = cfg.light and lights < 3
        if light then lights = lights + 1 end
        vh.draw_arrow3d(p.x, p.y, p.z, p.h, {
          size = (cfg.sizePct or 120) / 100 * (p.turn and 1.3 or 1), opacity = p.turn and 1 or fade, pitch = pitch,
          height = (cfg.heightPct or 250) / 100, lead = cfg.lead or 0, color = COLORS[cfg.color or 1],
          turn = p.turn ~= nil, style = cfg.look == 2 and "arrow" or "chevron", hover = cfg.hover, light = light})
        shown = shown + 1
      elseif flat(p, reach) then
        shown = shown + 1
      end
    end
  end
end)

local page = vh.page("Route arrows")
page:info("Set a waypoint: 3D arrows show the GPS route on the road ahead, the next turn brighter.")
-- Sections and sliders since VINCO 0.8.1; an older menu gets the same settings as plain rows.
local sections = page.section ~= nil and page.slider ~= nil
local function section(title) if sections then page:section(title) end end
local function slider(label, lo, hi, step, value, fn, unit)
  if sections then return page:slider(label, lo, hi, step, value, fn, unit) end
  local opts, at = {}, 1
  for v = lo, hi, step do opts[#opts + 1] = string.format("%g %s", v, unit or ""); if v <= value then at = #opts end end
  page:choice(label, opts, at, function(i) fn(lo + (i - 1) * step) end)
end

section("Route")
page:choice("Arrows", {"The whole way ahead", "Only near turns"}, cfg.mode, function(i) cfg.mode = i; save() end)
slider("How far ahead", 60, 240, 20, cfg.reachM, function(v) cfg.reachM = v; save() end, "m")
page:toggle("On foot too", cfg.onFoot, function(on) cfg.onFoot = on; save() end)

section("Look")
page:choice("Shape", {"Chevrons", "Arrows"}, cfg.look, function(i) cfg.look = i; save() end)
page:choice("Colour", {"Mint", "Blue", "Amber", "Pink", "White"}, cfg.color or 1, function(i) cfg.color = i; save() end)
slider("Size", 50, 200, 10, cfg.sizePct, function(v) cfg.sizePct = v; save() end, "%")
slider("Height of the body", 50, 400, 25, cfg.heightPct, function(v) cfg.heightPct = v; save() end, "%")
page:toggle("Floating (raised and tilted, easier to see from far)", cfg.hover, function(on) cfg.hover = on; save() end)
page:toggle("Light on the road under the next arrows (in testing)", cfg.light, function(on) cfg.light = on; save() end)

section("Steadiness (in testing)")
page:choice("Camera lead against jitter", {"Off", "1 frame", "2 frames"}, (cfg.lead or 0) + 1,
  function(i) cfg.lead = i - 1; save() end)
page:info("If the arrows lag or shake while you drive, try 1 frame; Off when they run ahead in turns.")
