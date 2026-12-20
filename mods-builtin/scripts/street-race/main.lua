-- Street race: record your own tracks by driving them, then race them against the clock. Checkpoints are glowing 3D
-- arrows on the road (vh.draw_arrow3d) and a marker on the map; the best time and the split at each checkpoint are kept
-- per track. A track that ends near its start can be driven in laps. Read-only for the game: nothing is spawned, no
-- money moves. Built-in mod of VINCO (MIT), off until you switch it on in MODS > Built-in. In testing.

local tracks = vh.store.get("tracks", {})   -- {name, cps = {{x, y, z, h}, ...}, best = ms or nil, splits = {ms, ...}}
local cfg = vh.store.get("cfg", {laps = 1, size = 2})
local SIZES = {0.8, 1.2, 1.7}
local MAX_TRACKS, MAX_CPS = 20, 100
local GAP, BEND = 120, 35          -- a checkpoint every 120 m, or after a bend of 35 degrees once 40 m on
local REACH = 14                    -- metres to pass a checkpoint
local rec, race = nil, nil         -- recording: {cps, last, lastH}; race: {t, state, i, lap, start, splits, mark}
local pick = 1

local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function car() local p = me(); return p and n("PED::GET_VEHICLE_PED_IS_USING", p, false) end
local function dist(a, b) local dx, dy, dz = a.x - b.x, a.y - b.y, a.z - b.z; return math.sqrt(dx * dx + dy * dy + dz * dz) end
local function headingTo(a, b) return math.deg(math.atan(-(b.x - a.x), b.y - a.y)) % 360 end
local function angleDiff(a, b) local d = (a - b + 540) % 360 - 180; return math.abs(d) end
local function save() vh.store.set("tracks", tracks) end
local function timeText(ms)
  if not ms then return "-" end
  return string.format("%d:%05.2f", ms // 60000, (ms % 60000) / 1000)
end
local function ground(v)
  local p = n("ENTITY::GET_ENTITY_COORDS", v, true)
  local h = n("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", v, true)
  return {x = p.x, y = p.y, z = p.z - math.max(0, math.min(h or 0.5, 2.0)), h = n("ENTITY::GET_ENTITY_HEADING", v)}
end
local function closedLoop(t) return #t.cps >= 4 and dist(t.cps[1], t.cps[#t.cps]) < 60 end
local names = {}
local page
local function rebuild() end   -- set below

-- ---------------------------------------------------------------------------------------------------- recording
local function startRecording()
  local v = car()
  if not v then return vh.notify("Street race: get into a vehicle first") end
  if race then return vh.notify("Street race: finish or give up the race first") end
  if #tracks >= MAX_TRACKS then return vh.notify("Street race: 20 tracks is the limit - delete one first") end
  local g = ground(v)
  rec = {cps = {g}, last = g, lastH = g.h}
  vh.notify("Street race: recording - drive the track, then 'Finish the track here'")
end
local function finishRecording()
  if not rec then return vh.notify("Street race: not recording") end
  local v = car()
  if v then
    local g = ground(v)
    if dist(g, rec.last) > 15 then table.insert(rec.cps, g) end
  end
  if #rec.cps < 3 then rec = nil; return vh.notify("Street race: a track needs at least 3 checkpoints - drive further") end
  for i = 1, #rec.cps - 1 do rec.cps[i].h = headingTo(rec.cps[i], rec.cps[i + 1]) end
  local t = {name = "Track " .. (#tracks + 1), cps = rec.cps}
  table.insert(tracks, t)
  rec = nil
  save()
  pick = #tracks
  rebuild()
  vh.notify(string.format("Street race: %s saved, %d checkpoints%s", t.name, #t.cps, closedLoop(t) and " (a loop: laps work)" or ""))
end

-- ---------------------------------------------------------------------------------------------------- racing
local function endRace(text)
  if race and race.mark then vh.marker_remove(race.mark) end
  race = nil
  if text then vh.notify(text) end
end
local function startRace()
  local t = tracks[pick]
  if not t then return vh.notify("Street race: record a track first") end
  if rec then return vh.notify("Street race: finish the recording first") end
  local laps = closedLoop(t) and cfg.laps or 1
  race = {t = t, state = "to_start", i = 1, lap = 1, laps = laps, splits = {}}
  race.mark = vh.marker_add(t.cps[1], "objective")
  if race.mark then vh.marker_name(race.mark, "Start: " .. t.name) end
  vh.notify("Street race: drive to the start of " .. t.name .. " (map marker) and stop there")
end

local function drawCheckpoint(t, i, big)
  local c = t.cps[i]
  if not c then return end
  vh.draw_arrow3d(c.x, c.y, c.z + 0.05, c.h, {size = SIZES[cfg.size] * (big and 1.0 or 0.7), turn = big, style = "chevron", opacity = big and 1 or 0.6})
end

local function hud(text, sub)
  vh.draw_rect(0.39, 0.07, 0.22, sub and 0.075 or 0.045, 0x0E1118C8)
  vh.draw_text(text, 0.50, 0.078, 0.026, 0xF2F2F7FF, 1)
  if sub then vh.draw_text(sub, 0.50, 0.112, 0.020, 0x58D6A8FF, 1) end
end

vh.on_frame(function()
  local v = car()
  if rec then
    if not v then return end
    local g = ground(v)
    local d = dist(g, rec.last)
    if (d >= GAP or (d >= 40 and angleDiff(g.h, rec.lastH) >= BEND)) and #rec.cps < MAX_CPS then
      table.insert(rec.cps, g); rec.last = g; rec.lastH = g.h
    end
    hud(string.format("RECORDING  %d checkpoints", #rec.cps))
    return
  end
  if not race then return end
  local t, now = race.t, vh.ticks()
  if not v then return endRace("Street race: you left the vehicle - race over") end
  local g = ground(v)
  if race.state == "to_start" then
    drawCheckpoint(t, 1, true)
    if dist(g, t.cps[1]) < REACH and n("VEHICLE::IS_VEHICLE_STOPPED", v) then race.state = "count"; race.go = now + 3000 end
  elseif race.state == "count" then
    local left = race.go - now
    drawCheckpoint(t, 2, true)
    if left > 0 then
      vh.draw_text(tostring(math.ceil(left / 1000)), 0.50, 0.40, 0.10, 0xF2F2F7FF, 1)
      if dist(g, t.cps[1]) > REACH * 2 then race.state = "to_start"; vh.notify("Street race: false start - back to the start") end
    else
      race.state = "run"; race.start = now; race.i = 2
      if race.mark then vh.marker_move(race.mark, t.cps[2]) end
      vh.notify("GO!")
    end
  elseif race.state == "run" then
    local c = t.cps[race.i]
    drawCheckpoint(t, race.i, true)
    drawCheckpoint(t, race.i + 1, false)
    local elapsed = now - race.start
    local sub
    if dist(g, c) < REACH then
      local idx = (race.lap - 1) * #t.cps + race.i
      race.splits[idx] = elapsed
      local best = t.splits and t.splits[idx]
      if best then race.delta = elapsed - best end
      race.i = race.i + 1
      if race.i > #t.cps then
        if race.lap < race.laps then race.lap = race.lap + 1; race.i = 2
        else
          local better = not t.best or elapsed < t.best
          if better then t.best = elapsed; t.splits = race.splits; save() end
          rebuild()
          return endRace(string.format("Street race: %s in %s%s", t.name, timeText(elapsed), better and " - new best!" or (" (best " .. timeText(t.best) .. ")")))
        end
      end
      if race.mark then vh.marker_move(race.mark, t.cps[race.i]) end
    end
    if race.delta then sub = string.format("%s%.2f s to your best", race.delta <= 0 and "-" or "+", math.abs(race.delta) / 1000) end
    hud(string.format("%s   CP %d/%d%s", timeText(elapsed), race.i - 1, #t.cps - 1, race.laps > 1 and ("   LAP " .. race.lap .. "/" .. race.laps) or ""), sub)
  end
end)
vh.on("player_died", function() if race then endRace("Street race: race over") end end)

-- ---------------------------------------------------------------------------------------------------- page
page = vh.page("Street race")
rebuild = function()
  page:clear()
  page:section("Race")
  names = {}
  for i, t in ipairs(tracks) do names[i] = string.format("%s (%d CP, best %s)", t.name, #t.cps, timeText(t.best)) end
  if #names == 0 then names = {"(no track yet)"} end
  pick = math.max(1, math.min(pick, #names))
  page:choice("Track", names, pick, function(i) pick = i end)
  page:action("Race this track", startRace)
  page:action("Give up the race", function() if race then endRace("Street race: given up") end end)
  page:choice("Laps (on a loop)", {"1", "2", "3", "5"}, ({[1] = 1, [2] = 2, [3] = 3, [5] = 4})[cfg.laps] or 1, function(i)
    cfg.laps = ({1, 2, 3, 5})[i]; vh.store.set("cfg", cfg)
  end)
  page:section("Tracks")
  page:action("Record a new track", startRecording)
  page:action("Finish the track here", finishRecording)
  page:action("Rename the track", function()
    local t = tracks[pick]
    if not t then return end
    vh.ask_text("Track name", t.name, function(text) if text ~= "" then t.name = text; save(); rebuild() end end)
  end)
  page:action("Forget the best time", function() local t = tracks[pick]; if t then t.best = nil; t.splits = nil; save(); rebuild() end end)
  page:action("Delete the track", function()
    if race and race.t == tracks[pick] then endRace() end
    if tracks[pick] then table.remove(tracks, pick); save(); rebuild(); vh.notify("Street race: track deleted") end
  end)
  page:section("Look")
  page:choice("Arrow size", {"Small", "Medium", "Large"}, cfg.size, function(i) cfg.size = i; vh.store.set("cfg", cfg) end)
  page:info("Stop at the start to begin; leaving the car or dying ends the race. Up to 20 tracks of 100 checkpoints.")
end
rebuild()
