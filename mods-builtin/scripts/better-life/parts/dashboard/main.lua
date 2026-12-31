-- Speedometer and trip computer. Part of Better Life (VINCO, PolyForm Noncommercial 1.0.0); it also runs as a mod of its own.
-- With VINCO's menu it can use the menu's own speedometer and trip computer (vh.row, permission "menu") and puts
-- their switches back as they were when it goes off. Without that, or when you choose "Simple", it draws the speed
-- itself (vh.draw_*) and keeps its own trip: distance, time, average and top speed since the last reset.
-- logbook.lua writes every drive down and tells the other parts (event "trip").

local page = vh.page("Speedometer and trip computer")
local function n(name, ...) return vh.native(name, ...) end
local function imperial() return vh.has("units") and vh.units() == "imperial" end
local hosted = vh.has("row") and vh.has("row_state")
local canDraw = vh.has("draw_text") and vh.has("draw_rect")

local LOOKS = hosted and {"The menu's speedometer", "Simple"} or {"Simple"}
local cfg = vh.store.get("cfg", {look = 1, trip = true, onFoot = false, place = 1})
local trip = vh.store.get("trip", {m = 0, ms = 0, top = 0})
if cfg.book == nil then cfg.book = true end
local function save() vh.store.set("cfg", cfg) end
local function simple() return not hosted or cfg.look == 2 end

-- The menu's rows this part switched, with what they were before.
local before = {}
local function menuRow(tab, row, value)
  if not hosted then return end
  local ok, was = vh.row_state(tab, row)
  if not ok then vh.log("dashboard: " .. tab .. " > " .. row .. ": " .. tostring(was)); return end
  if before[tab .. "|" .. row] == nil then before[tab .. "|" .. row] = {tab = tab, row = row, was = was} end
  if was ~= value then vh.row(tab, row, value) end
end
local function menuBack()
  for _, b in pairs(before) do vh.row(b.tab, b.row, b.was) end
  before = {}
end
local function apply()
  if simple() then menuBack()
  else
    menuRow("View", "Speedometer", true)
    menuRow("Handling", "Trip computer (NUM 3)", cfg.trip)
  end
end

local riding = false  -- somebody else is at the wheel: nothing to show and no trip
local function car()
  local me = n("PLAYER::PLAYER_PED_ID")
  local v = me and n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  v = v and v ~= 0 and v or nil
  riding = v ~= nil and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1) ~= me
  if riding then return nil, nil end
  return v, me
end
local function fmtSpeed(ms)
  if imperial() then return string.format("%d", math.floor(ms * 2.23694 + 0.5)), "mph" end
  return string.format("%d", math.floor(ms * 3.6 + 0.5)), "kph"
end
local function fmtDist(m)
  if imperial() then return string.format("%.1f mi", m / 1609.344) end
  return string.format("%.1f km", m / 1000)
end
local function fmtTime(ms)
  local s = math.floor(ms / 1000)
  return string.format("%d:%02d:%02d", s // 3600, (s // 60) % 60, s % 60)
end

local book = load(vh.read_file("logbook.lua"), "=logbook")()(vh, {n = n, cfg = cfg, dist = fmtDist, time = fmtTime})
-- A load: that drive did not happen. The other one of the two: the drive is theirs and is written into their book first, without a word
-- (until 2026-12-26 it was dropped here before the book saw who is played).
vh.on("player_spawned", function() book.turn() book.drop() end)

-- The trip: four times a second, only while moving in a vehicle.
local last = vh.ticks()
local speedNow, inCar = 0, false
-- What the Simple look writes. Built here, four times a second with the speed it shows: the frame only draws it (until 2026-12-26 every
-- picture asked the menu for its units up to five times and put the same words together anew).
local lines
local function words()
  lines = nil
  if not canDraw or riding or not simple() or not (inCar or cfg.onFoot) then return end
  if vh.has("shown") and vh.shown("speed") then return end      -- the menu's speedometer is on: never two
  local num, unit = fmtSpeed(speedNow)
  lines = {num, unit}
  if cfg.trip and inCar then
    local avg = trip.ms > 0 and trip.m / (trip.ms / 1000) or 0
    local a, au = fmtSpeed(avg)
    local t, tu = fmtSpeed(trip.top)
    lines[3] = fmtDist(trip.m) .. "   " .. fmtTime(trip.ms)
    lines[4] = "avg " .. a .. " " .. au .. "   top " .. t .. " " .. tu
  end
end
vh.every(250, function()
  local now = vh.ticks()
  local dt = math.min(now - last, 1000)
  last = now
  local v, me = car()
  inCar = v ~= nil
  local e = v or (cfg.onFoot and me) or nil
  speedNow = e and n("ENTITY::GET_ENTITY_SPEED", e) or 0
  book.tick(v, v and speedNow > 0.5 and speedNow * dt / 1000 or 0, dt)
  if v and speedNow > 0.5 then
    trip.m = trip.m + speedNow * dt / 1000
    trip.ms = trip.ms + dt
    if speedNow > trip.top then trip.top = speedNow end
  end
  words()
end)
local kept = trip.m
vh.every(15000, function() if trip.m ~= kept then kept = trip.m; vh.store.set("trip", trip) end end)

local PLACE = {{0.985, 0.90}, {0.985, 0.08}, {0.5, 0.93}}   -- bottom right, top right, bottom centre
if canDraw then
  vh.on_frame(function()
    local l = lines
    if not l then return end
    local p = PLACE[cfg.place] or PLACE[1]
    local align = cfg.place == 3 and 1 or 2
    vh.draw_text(l[1], p[1], p[2] - 0.045, 0.055, 0xF2F2F7FF, align)
    vh.draw_text(l[2], p[1], p[2] + 0.012, 0.018, 0xB8BEC9FF, align)
    if l[3] then
      vh.draw_text(l[3], p[1], p[2] + 0.034, 0.016, 0x8FF0D0FF, align)
      vh.draw_text(l[4], p[1], p[2] + 0.052, 0.014, 0xB8BEC9FF, align)
    end
  end)
end

if page.section then page:section("Speedometer") end
page:choice("Look", LOOKS, math.min(cfg.look, #LOOKS), function(i) cfg.look = hosted and i or 2; save(); apply() end)
if page.help then page:help("The menu's speedometer is the round one with its own settings on ME > View. Simple is plain text drawn by this part; it is what you get without VINCO's menu.") end
page:choice("Place (Simple)", {"Bottom right", "Top right", "Bottom centre"}, cfg.place, function(i) cfg.place = i; save() end)
page:toggle("Also on foot (Simple)", cfg.onFoot, function(on) cfg.onFoot = on; save() end)
if page.section then page:section("Trip computer") end
page:toggle("Trip computer", cfg.trip, function(on) cfg.trip = on; save(); apply() end)
if page.status then
  page:status("Distance", function() return fmtDist(trip.m) end)
  page:status("Driving time", function() return fmtTime(trip.ms) end)
  page:status("Top speed", function() local a, u = fmtSpeed(trip.top); return a .. " " .. u end)
end
page:action("Set the trip to zero", function()
  trip = {m = 0, ms = 0, top = 0}                -- metres, milliseconds at the wheel, highest speed
  vh.store.set("trip", trip)
  vh.notify("The trip starts at zero")
end)
if page.section then page:section("Logbook") end
page:toggle("Write my drives down", cfg.book, function(on) cfg.book = on; save() end)
if page.help then page:help("From, to, distance and time of every drive of 200 m and more. It ends when you have been out of the car for a minute. Read it in the phone's Documents, under Vehicles.") end
if page.status then
  page:status("This drive", function() local c = book.now(); return c and fmtDist(c.m) .. " from " .. c.from .. (c.work and ", work" or "") or "-" end)
  page:status("The last drive", function() local b = book.first(); return b and book.line(b) .. ", " .. fmtDist(b.m) .. ", " .. (b.work and "work" or "private") or "none yet" end)
  page:status("Today", function() return fmtDist(book.sum()) .. ", " .. fmtDist(book.sum("work")) .. " of it for work" end)
  page:status("The last 7 days", function() local w = book.week(); return fmtDist(w.all) .. ", " .. fmtDist(w.work) .. " of it for work" end)
  page:status("This car in all", function() local v = car(); return v and fmtDist(book.total(v)) or "-" end)
end
page:action("The last drive: private or work", function()
  local b = book.flip(1)
  vh.notify(b and (b.work and "Written down as work: " or "Written down as private: ") .. book.line(b) or "No drive is written down yet")
end)
if page.help then page:help("A drive during a job is work by itself. Work drives lower the tax in Economy.") end
if not canDraw then page:info("This menu cannot draw for mods: only the trip values on this page work.") end

if not hosted then cfg.look = 2 end
if vh.has("on_stop") then                         -- before the first row is touched
  vh.on_stop(function()
    book.stop()
    vh.store.set("trip", trip)
    menuBack()
  end)
end
apply()
