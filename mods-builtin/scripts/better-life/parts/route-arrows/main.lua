-- Route arrows: the game's GPS route as glowing 3D arrows on the road ahead, the next turn brighter. Built-in mod of
-- VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS > Library; off, it costs nothing. In testing.
-- The route comes from the menu (vh.gps_route: the navigation's copy of the game's GPS route, points on the ground
-- every 8 m, kept in place along the road). vh.draw_arrow3d (since 2026-12-20) draws each as a solid body in
-- perspective; on an older menu the flat arrows of vh.world_to_screen + vh.draw_arrow stand in.
-- 2026-12-25: they lie on your side of the road and as steep as it is there, come and go softly, light up some seconds before a turn, and
-- a mark stands at the goal. Where they lie and how steep comes with each point (lx, ly, pitch); an older menu gives the middle of the road.
-- At most 25 arrows; a waypoint must be set, nothing runs without one.
-- Words: twice a second the next turn within 300 m is read from the same route: left or right from its headings, the street behind it from
-- vh.street. Close to the goal Map markers is asked once what stands there ("place_find"), whether that is open, and for a car park near it.

local REACH = {80, 140, 200}
local COLORS = {"mint", "blue", "amber", "pink", "white"}
local SIZE = {0.75, 1.0, 1.3}
local cfg = vh.store.get("cfg", {mode = 1, reach = 2, onFoot = false})
cfg.look = cfg.look or 1      -- 1 chevrons, 2 arrows
cfg.size = cfg.size or 2
-- 2026-12-20: flat on the road is the default (floating stays a choice); older saved settings switch to flat once
if (cfg.v or 1) < 2 then cfg.hover = false; cfg.v = 2; vh.store.set("cfg", cfg) end
cfg.light = cfg.light or false
if cfg.lane == nil then cfg.lane = true end      -- on your side of the road
if cfg.early == nil then cfg.early = true end    -- the arrows before a turn light up
if cfg.mark == nil then cfg.mark = true end      -- a mark at the goal
-- 2026-12-20 (0.8.1): size, height and reach as sliders; bigger, taller arrows by default (flat ones were hard to see)
if (cfg.v or 1) < 3 then
  cfg.sizePct = math.max(120, math.floor((SIZE[cfg.size] or 1) * 100 + 0.5))
  cfg.heightPct = 250
  cfg.reachM = REACH[cfg.reach] or 140
  cfg.lead = 0
  cfg.v = 3
  vh.store.set("cfg", cfg)
end
-- 2026-12-21: flat on the road, almost no body (they stood out like blocks); a saved height goes down once
if cfg.v < 4 then
  cfg.heightPct = 25
  cfg.hover = false
  cfg.v = 4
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

-- ---------------------------------------------------------------------------------------------------- the next turn in words
local told                                       -- {text, sub, at}: on the screen
local goal                                       -- what is known about the goal: {x, y, name, open, park, asked, said}
if cfg.words == nil then cfg.words = true end
if cfg.there == nil then cfg.there = true end
local function dist(d)
  if vh.has("units") and vh.units() == "imperial" then return string.format("%d yd", math.floor(d * 1.0936 / 10 + 0.5) * 10) end
  return string.format("%d m", math.floor(d / 10 + 0.5) * 10)
end
local function roadAt(p)
  if not vh.has("street") then return end
  local road = vh.street({x = p.x, y = p.y, z = p.z})
  return road
end
local function nextTurn(pts)                     -- -> metres, "Left" and so on, the street behind it; nil: none in sight
  for i, p in ipairs(pts) do
    if p.turn and p.d > 5 then
      local before, after = pts[math.max(1, i - 2)], pts[math.min(#pts, i + 3)]
      local by = (after.h - before.h + 180) % 360 - 180      -- the game's headings grow to the left
      local way = math.abs(by) > 150 and "Turn round" or by > 100 and "Sharp left" or by > 25 and "Left" or by > 8 and "Keep left"
        or by < -100 and "Sharp right" or by < -25 and "Right" or by < -8 and "Keep right" or "Straight on"
      local road, now = roadAt(after), roadAt(before)
      return p.d, way, road ~= now and road or nil
    end
  end
end
local function driver()                          -- you, when the words are for you: at the wheel, or on foot when that is wanted
  local me = n("PLAYER::PLAYER_PED_ID")
  local car = me and n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  if not me or not car and not cfg.onFoot or car and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) ~= me then return end
  return me
end
local function mission() return vh.has("mission") and vh.mission() end
local function cut(s, most)                      -- never through the middle of a letter
  if #s <= most then return s end
  return (s:sub(1, (utf8.offset(s, 0, most + 1) or most + 1) - 1))
end
vh.on("place_found", function(_, v)
  if not goal or type(v) ~= "table" or type(v.list) ~= "table" or v["for"] ~= "route-arrows" and v["for"] ~= "route-arrows.park" then return end
  local best, far
  for _, s in ipairs(v.list) do
    if type(s) == "table" and tonumber(s.x) and tonumber(s.y) then
      local d = math.sqrt((s.x - goal.x) ^ 2 + (s.y - goal.y) ^ 2)
      if not far or d < far then best, far = s, d end
    end
  end
  if v["for"] == "route-arrows" then
    if best and far < 45 then goal.name, goal.open = cut(tostring(best.name), 60), best.open end
  elseif best and far < 400 then goal.park = cut(tostring(best.name), 60) .. ", " .. dist(far) .. " from there" end
end)
local function arrive(me)                        -- close to the goal
  if not cfg.there or not n("HUD::IS_WAYPOINT_ACTIVE") then goal = nil return end
  local w, p = n("MAP::_GET_WAYPOINT_COORDS"), n("ENTITY::GET_ENTITY_COORDS", me, true)
  if not w or not p then return end
  if goal and math.abs(goal.x - w.x) + math.abs(goal.y - w.y) > 5 then goal = nil end
  local d = math.sqrt((w.x - p.x) ^ 2 + (w.y - p.y) ^ 2)
  if d > 350 or d < 15 then return end
  if not goal then
    goal = {x = w.x, y = w.y, asked = vh.ticks()}
    if not vh.better or vh.better.running("map-markers") then      -- as a mod of its own: whoever is there answers
      vh.emit("place_find", {["for"] = "route-arrows", kinds = {"food", "shop", "fun", "sight", "hotel", "service", "transport", "help", "gas"}, from = 0, to = 420, most = 40})
      vh.emit("place_find", {["for"] = "route-arrows.park", kinds = {"parking"}, from = 0, to = 800, most = 12})
    end
  elseif not goal.said and d < 250 and vh.ticks() - goal.asked > 900 then
    goal.said = true
    if not goal.name and not goal.park then return end
    vh.note{kind = "info", title = goal.name or "Nearly there", text = (goal.name and (goal.open == false and "Usually closed at this hour. " or goal.open and "Usually open at this hour. " or "") or "") ..
      (goal.park and "Car park: " .. goal.park or goal.name and goal.open == nil and "You are nearly there." or "")}
  end
end
vh.every(500, function()
  if not cfg.words and not cfg.there then told = nil return end
  local me = not vh.paused() and not mission() and driver()
  if not me then told = nil return end
  arrive(me)
  local pts = cfg.words and vh.gps_route(300, STEP)
  local d, way, road
  if pts then d, way, road = nextTurn(pts) end
  told = d and {text = way .. (road and ", " .. road or ""), sub = "in " .. dist(d), at = vh.ticks()} or nil
end)
local function words()
  if not told or not cfg.words or not vh.has("draw_text") or vh.ticks() - told.at > 1500 then return end
  if vh.has("shown") and vh.shown("turn") then return end      -- the menu's navigation widget or minimap has the next turn
  vh.draw_text(told.text, 0.5008, 0.8012, 0.024, 0x000000B0, 1)
  vh.draw_text(told.text, 0.5, 0.80, 0.024, 0xF2F5F9F0, 1)
  vh.draw_text(told.sub, 0.5, 0.829, 0.017, 0x8FF0D0F0, 1)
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

-- ------------------------------------------------------------------------------------------------- the arrows
local SOFT = 350                                 -- ms to come or to go
local may, kph = false, 0                        -- the road is yours now, and how fast you are
vh.every(100, function()
  may = false
  if vh.paused() or not cfg.missions and mission() then return end
  local me = driver()
  if not me then return end
  local v = n("ENTITY::GET_ENTITY_SPEED", me)
  may, kph = true, (tonumber(v) or 0) * 3.6
end)

-- What is on the road: one table for each point of the route, kept while it is there, so that nothing is made anew in every frame.
local lying, was = {}, 0
local function soft(v) v = math.max(0, math.min(1, v)) return v * v * (3 - 2 * v) end
local function lit(p)                            -- 0 to 1: how much this arrow announces the turn after it
  if p.turn then return 1 end
  if not cfg.early or not p.to then return 0 end
  local ahead = math.max(60, math.min(180, kph / 3.6 * 7))      -- seven seconds before you are there
  return soft((ahead - p.d - p.to) / 20) * soft((48 - p.to) / 16)
end
-- Where the arrow is by now, seen from the bonnet: 0 beside or behind the car. The distance along the route alone left arrows behind it: one that
-- was passed faded where it lay, 14 m behind at 90 mph, and a route that begins with a turn back lies behind you altogether (2026-12-28).
local nose                                       -- {x, y, fx, fy} of the car you drive, read once a frame
local function inFront(a)
  if not nose then return 1 end
  local dx, dy = a.x - nose.x, a.y - nose.y
  local on, beside = dx * nose.fx + dy * nose.fy, math.abs(dx * nose.fy - dy * nose.fx)
  return beside < 6 and soft((on - 4 - kph / 40) / 6) or soft((on + 1) / 5)
end
local function whereNose()
  nose = nil
  local me = may and n("PLAYER::PLAYER_PED_ID")
  local car = me and n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  if not car or car == me then return end
  local at, h = n("ENTITY::GET_ENTITY_COORDS", car, true), n("ENTITY::GET_ENTITY_HEADING", car)      -- radians
  if type(at) == "table" and type(h) == "number" then nose = {x = at.x, y = at.y, fx = -math.sin(h), fy = math.cos(h)} end
end
local function draw(a, light)
  local p, o = a.p, a.o
  local glow = p.goal and 0 or lit(p)
  -- the far end and the bonnet are soft, too
  local fade = math.max(0.3, 1 - (p.d / a.reach) ^ 2) * soft((a.reach - p.d) / 24 + 0.1) * soft((p.d - 4) / 9)
  if p.goal then fade = soft((a.reach - p.d) / 24 + 0.1) else fade = fade + (soft((p.d - 4) / 9) - fade) * glow end
  o.size, o.opacity, o.pitch = (cfg.sizePct or 120) / 100 * (1 + 0.3 * glow), fade * soft(a.shown) * (p.goal and 1 or inFront(a)), a.pitch
  o.height, o.lead, o.color = (cfg.heightPct or 25) / 100, cfg.lead or 0, COLORS[cfg.color or 1]
  o.turn, o.style = glow > 0 and glow or false, p.goal and "goal" or cfg.look == 2 and "arrow" or "chevron"
  o.hover, o.light = cfg.hover, light
  vh.draw_arrow3d(a.x, a.y, p.z, p.h, o)
end

vh.on_frame(function()
  if vh.paused() then lying = {} return end
  words()
  local reach = cfg.reachM or 140
  local pts = may and vh.gps_route(reach, STEP)
  if not pts and not next(lying) then return end
  if pts and not probed and pts[1] then
    probed = true
    vh.log(string.format("probe: %d route points, the first %.1f m ahead; %s", #pts, pts[1].d, has3d and "3D arrows" or "flat arrows"))
  end
  whereNose()
  local now = vh.ticks()
  local part = math.min(100, now - was) / SOFT
  was = now
  for _, a in pairs(lying) do a.here = false end
  local shown, lights = 0, 0
  for i, p in ipairs(pts or {}) do
    if shown >= 25 then break end
    -- not right under the car or the player, and only near turns when asked
    if p.goal and cfg.mark and has3d or not p.goal and p.d > (p.id and 4 or 7) and (cfg.mode == 1 or nearTurn(pts, i)) then
      if has3d then
        local x, y = p.x, p.y
        if cfg.lane and p.lx and not p.goal then x, y = p.lx, p.ly end
        local id = p.id or -i                    -- an older menu does not say which is which
        local a = lying[id]
        if not a or p.id and math.abs(a.x - x) + math.abs(a.y - y) > 6 then a = {shown = p.id and 0 or 1, o = {}} lying[id] = a end
        local prev, nxt = pts[i - 1] or p, pts[i + 1] or p
        a.p, a.x, a.y, a.reach, a.here = p, x, y, reach, true
        a.pitch = p.pitch or math.deg(math.atan(nxt.z - prev.z, math.max(1, nxt.d - prev.d)))
        a.shown = math.min(1, a.shown + part)
        local light = cfg.light and lights < 3 and not p.goal
        if light then lights = lights + 1 end
        draw(a, light)
        shown = shown + 1
      elseif flat(p, reach) then
        shown = shown + 1
      end
    end
  end
  for id, a in pairs(lying) do
    if not a.here then
      a.shown = a.p.id and a.shown - part or 0
      if a.shown <= 0 then lying[id] = nil else draw(a, false) end
    end
  end
end)

local page = vh.page("Route arrows")
page:section("Status")
page:status("Route", function()
  local r = vh.gps_route and vh.gps_route()
  return type(r) == "table" and #r > 0 and "on the road" or "no waypoint"
end)
page:status("The next turn", function() return told and told.text .. ", " .. told.sub or "-" end)
page:help("Set a waypoint on the map: arrows show the game's GPS route on the road ahead, the next turn brighter, and a mark stands at the goal. Not while somebody else drives.")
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
page:toggle("On your side of the road", cfg.lane, function(on) cfg.lane = on; save() end)
page:help("The game's route runs along the middle of many roads. The menu sees where you drive and lays the arrows there; until then half a lane to the right. In testing.")
page:toggle("Light up before a turn", cfg.early, function(on) cfg.early = on; save() end)
page:help("The arrows before the next turn grow and glow, the earlier the faster you are.")
page:toggle("A mark at the goal", cfg.mark, function(on) cfg.mark = on; save() end)
page:toggle("During missions too", cfg.missions == true, function(on) cfg.missions = on; save() end)
page:help("Off: a mission has the road to itself, and the arrows come back after it.")

section("Words")
page:toggle("The next turn in words", cfg.words, function(on) cfg.words = on; told = nil; save() end)
page:help("Left or right, the name of the street, and how far it is, at the bottom of the screen. At the wheel, and on foot when the arrows are on there too.")
page:toggle("Say what is at the goal", cfg.there, function(on) cfg.there = on; goal = nil; save() end)
page:help("Shortly before the waypoint: the name of the place, whether it is usually open, and the nearest car park. Needs the Map markers part.")

section("Look")
page:choice("Shape", {"Chevrons", "Arrows"}, cfg.look, function(i) cfg.look = i; save() end)
page:choice("Colour", {"Mint", "Blue", "Amber", "Pink", "White"}, cfg.color or 1, function(i) cfg.color = i; save() end)
slider("Size", 50, 200, 10, cfg.sizePct, function(v) cfg.sizePct = v; save() end, "%")
slider("Height of the body", 0, 400, 25, cfg.heightPct, function(v) cfg.heightPct = v; save() end, "%")
page:toggle("Floating (raised and tilted, easier to see from far)", cfg.hover, function(on) cfg.hover = on; save() end)
page:toggle("Light on the road under the next arrows (in testing)", cfg.light, function(on) cfg.light = on; save() end)

section("Steadiness (in testing)")
page:choice("Camera lead against jitter", {"Off", "1 frame", "2 frames"}, (cfg.lead or 0) + 1,
  function(i) cfg.lead = i - 1; save() end)
page:help("If the arrows lag or shake while you drive, try 1 frame; Off when they run ahead in turns.")
page:section("Keys")
page:key("turns", "Whole way / only near turns", nil, function()
  cfg.mode = cfg.mode == 1 and 2 or 1
  save()
  vh.notify(cfg.mode == 1 and "Route arrows: the whole way" or "Route arrows: only near turns")
end)
