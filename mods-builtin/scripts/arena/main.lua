-- Arena: waves of opponents at a place of your choice, away from the life of the city. Between two waves you pick one of three helps.
-- Built-in mod of VINCO (PolyForm Noncommercial 1.0.0). In testing: nothing of it has been seen in the game yet.
-- Everything goes back at the end: the opponents are gone, your health is what it was, the magazine empties again, and the police count
-- as before. It gives you no weapon and takes none; what you fire is your own ammunition.
-- At most three at once, as all mods together may have; the switch "Up to six at once" is off.

local ID = "arena"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local function n(name, ...) return vh.native(name, ...) end
local function log(...) vh.log("arena: " .. string.format(...)) end
local LOOKS = {"a_m_x_aa_criminalcity_casual_mixed_mid_00", "a_m_y_aa_streetwear_casual_mixed_mid_00", "a_m_y_aa_hiphop_casual_mixed_mid_00", "a_m_y_aa_motocrosscity_casual_mixed_mid_00"}
local WAVES = {3, 5, 10, 1000}
local RANGE, QUIET = 70, 6                        -- metres you may go; so many people nearby are too many
local BREAK, REST = 15000, 30000
local cfg
local run                                         -- {at, wave, left (still to come), foes, beaten, since, phase = "fight" or "break", ...}
local spot = vh.store.get("place", nil)
local best = vh.store.get("best", {})
best = {wave = tonumber(best.wave) or 0, beaten = tonumber(best.beaten) or 0, seconds = tonumber(best.seconds) or 0}
local cap                                         -- the most possible stars, held at none: {was}

local function clock(ms) return string.format("%d:%02d", ms // 60000, ms // 1000 % 60) end
local function capBack()                          -- somebody else set it meanwhile: theirs
  if cap and n("PLAYER::GET_MAX_WANTED_LEVEL") == 0 then n("PLAYER::SET_MAX_WANTED_LEVEL", cap.was) end
  cap = nil
end
local function finish(why, text)
  if not run then return end
  local r = run
  run = nil
  for _, f in ipairs(r.foes) do f.q.gone = nil S.leave(f.q, why, "now") end
  vh.task_line("arena")
  if r.panel then vh.note_close(r.panel) end
  if r.clip then n("WEAPON::SET_PED_INFINITE_AMMO_CLIP", r.clip, false) end
  capBack()
  local me = S.me()
  if me and S.alive(me) and why ~= "loaded" and n("ENTITY::GET_ENTITY_HEALTH", me) < r.health then n("ENTITY::SET_ENTITY_HEALTH", me, r.health, nil, false, false) end
  local seconds = (vh.ticks() - r.since) // 1000
  log("over: %s, %d waves, %d beaten, %d s", why, r.done, r.beaten, seconds)
  local record = r.done > best.wave or r.done == best.wave and r.beaten > best.beaten
  if record and r.beaten > 0 then best = {wave = r.done, beaten = r.beaten, seconds = seconds}; vh.store.set("best", best) end
  if why ~= "loaded" and why ~= "off" then
    vh.note{kind = record and r.beaten > 0 and "receipt" or "info", title = "Arena", seconds = 12, amount = record and r.beaten > 0 and "Best mark" or nil,
      text = string.format("%s Waves: %d. Opponents: %d. Time: %s.", vh.translate(text), r.done, r.beaten, clock(seconds * 1000))}
  end
end

-- ---------------------------------------------------------------- a wave
local function size(wave) return math.max(1, math.min(cfg.six and 6 or 3, 3 + (wave - 1) // 2)) end
local function nextWave()
  local r = run
  r.wave = r.wave + 1
  r.phase, r.left, r.waveAt, r.nextAt = "fight", math.max(1, size(r.wave) - (r.help == "fewer" and 1 or 0)), vh.ticks(), 0
  r.aim = math.min(60, 15 + r.wave * 5) // (r.help == "aim" and 2 or 1)
  if r.help == "clip" then r.clip = S.me(); n("WEAPON::SET_PED_INFINITE_AMMO_CLIP", r.clip, true)
  elseif r.clip then n("WEAPON::SET_PED_INFINITE_AMMO_CLIP", r.clip, false); r.clip = nil end
  r.help = nil
  log("wave %d: %d opponents, aim %d", r.wave, r.left, r.aim)
end
local function weapon(wave)
  if cfg.weapons == 1 then return nil end
  if cfg.weapons == 3 and wave >= 4 and math.random(3) == 1 then return "weapon_pistol" end
  return math.random(2) == 1 and "weapon_knife" or nil
end
local function add(r)                              -- one more, behind you or at the side; from a timer
  local me = S.me()
  if not me or run ~= r then return end
  local here, cam = S.pos(me), n("CAM::GET_GAMEPLAY_CAM_ROT", 2)
  local back = (cam and cam.z or 0) + math.pi            -- radians, as S.approach takes it
  local at
  for _, turn in ipairs({0, 0.6, -0.6, 1.2, -1.2, 1.8, -1.8}) do
    local a, d = back + turn + math.random() * 0.3, 24 + math.random() * 10
    local p = {x = here.x - math.sin(a) * d, y = here.y + math.cos(a) * d, z = here.z}
    if not S.seen(p) then at = p break end
  end
  if not at then return end
  local wave = r.wave
  local counted = #r.foes < 3
  local f = {}
  local q, why = S.person{model = LOOKS[math.random(#LOOKS)], at = at, heading = math.atan(-(here.x - at.x), here.y - at.y), guest = not counted, gone = function(how)
    if run ~= r then return end
    for i, x in ipairs(r.foes) do if x == f then table.remove(r.foes, i) break end end
    if how == "dead" or how == "beaten" then r.beaten = r.beaten + 1 end
  end}
  if not q then
    r.fails = (r.fails or 0) + 1
    log("nobody came: %s", why)
    return
  end
  r.fails = 0
  f.q, f.taskAt = q, vh.ticks()
  r.foes[#r.foes + 1] = f
  r.left = r.left - 1
  n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", q.ped, true)
  n("PED::SET_PED_ACCURACY", q.ped, r.aim)
  local arm = weapon(wave)
  if arm then vh.give_weapon(q.ped, arm) end
  n("TASK::TASK_COMBAT_PED", q.ped, me, 0, 0, 0, 0)
end
local HELPS = {
  health = {"Full health", "now"}, clip = {"A magazine that does not run empty", "one wave"}, fewer = {"One opponent fewer", "one wave"},
  aim = {"They aim half as well", "one wave"}, rest = {"Half a minute to rest", "now"},
}
local function pause()                             -- between two waves: one of three helps
  local r = run
  r.phase, r.breakTill = "break", vh.ticks() + BREAK
  local pick, options = {"clip", "fewer", "aim", "rest"}, {{id = "health", text = HELPS.health[1], right = HELPS.health[2]}}
  for _ = 1, 2 do
    local id = table.remove(pick, math.random(#pick))
    options[#options + 1] = {id = id, text = HELPS[id][1], right = HELPS[id][2]}
  end
  r.panel = vh.talk{name = "Arena", text = "Pick one help before the next wave.", options = options, seconds = 14, on_answer = function(id)
    if run ~= r or r.phase ~= "break" or not HELPS[id] or r.help then return end
    r.help, r.panel = id, nil
    log("help: %s", id)
    local me = S.me()
    if id == "health" and me then n("ENTITY::SET_ENTITY_HEALTH", me, n("ENTITY::GET_ENTITY_MAX_HEALTH", me, false), nil, false, false) end
    r.breakTill = vh.ticks() + (id == "rest" and REST or 4000)
  end}
end

local function start()
  if run then return vh.notify("Arena: it is running already") end
  local me = S.me()
  if not S.free() then return vh.notify("Arena: not during a mission or with the police behind you") end
  if S.car(me) then return vh.notify("Arena: get out of the car first") end
  if n("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) ~= 0 then return vh.notify("Arena: not in here, go outside") end
  local people = 0
  for _, p in ipairs(vh.nearby_people(60, 24)) do if p ~= me and S.alive(p) and n("PED::IS_PED_HUMAN", p) then people = people + 1 end end
  if people >= QUIET then return vh.notify("Arena: too many people here. A field, a beach or an empty car park is better") end
  run = {at = S.pos(me), wave = 0, done = 0, beaten = 0, foes = {}, left = 0, since = vh.ticks(), health = n("ENTITY::GET_ENTITY_HEALTH", me), phase = "break", breakTill = vh.ticks() + 5000}
  if cfg.police then
    local was = n("PLAYER::GET_MAX_WANTED_LEVEL")
    if type(was) == "number" and was > 0 then cap = {was = was}; n("PLAYER::SET_MAX_WANTED_LEVEL", 0) end
  end
  vh.emit("event_running", {id = ID})
  log("starts, %d people nearby", people)
  vh.notify("Arena: the first wave comes in five seconds")
end

-- ---------------------------------------------------------------- twice a second
local told = 0
local way                                         -- to the place you remembered: {at, mark}
local function arrived()
  if not way then return end
  if way.mark then vh.marker_remove(way.mark) end
  way = nil
  vh.emit("guide_off", {from = "Arena"})
end
vh.every(500, function()
  if vh.paused() then return end
  local me, now = S.me(), vh.ticks()
  if not me then return end
  if way and S.far(S.pos(me), way.at) < 25 then arrived() end
  local r = run
  if not r then return end
  if vh.has("mission") and vh.mission() == true then return finish("mission", "A mission begins.") end
  if not S.alive(me) then return finish("dead", "You went down.") end
  local here = S.pos(me)
  if S.far(here, r.at) > RANGE then return finish("away", "You left the place.") end
  if n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) > 0 then return finish("police", "The police are coming, the arena closes.") end
  if cfg.safe and n("ENTITY::GET_ENTITY_HEALTH", me) < 0.25 * n("ENTITY::GET_ENTITY_MAX_HEALTH", me, false) then return finish("beaten", "You are beaten.") end
  if now - told > 5000 then told = now; vh.emit("event_running", {id = ID}) end
  for i = #r.foes, 1, -1 do
    local f = r.foes[i]
    local ped = f and f.q.ped
    if f and S.alive(ped) then
      if n("ENTITY::GET_ENTITY_HEALTH", ped) < 0.35 * n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false) then S.leave(f.q, "beaten", "flee")
      elseif S.far(S.pos(ped), here) > 100 then S.leave(f.q, "lost", "now")
      elseif now - f.taskAt > 5000 then
        f.taskAt = now
        if not n("PED::IS_PED_IN_COMBAT", ped, me) then n("TASK::TASK_COMBAT_PED", ped, me, 0, 0, 0, 0) end
      end
    end
  end
  if r.phase == "break" then
    if now >= r.breakTill then nextWave() end
  elseif r.left > 0 then
    if now >= r.nextAt and #r.foes < (cfg.six and 6 or 3) and (S.room() > 0 or #r.foes >= 3) then r.nextAt = now + 1500; vh.after(0, function() add(r) end) end
    if #r.foes == 0 and (r.fails or 0) >= 4 or #r.foes == 0 and now - r.waveAt > 45000 then return finish("nobody", "Nobody else is coming.") end
  elseif #r.foes == 0 then
    r.done = r.wave
    log("wave %d is done after %.0f s", r.wave, (now - r.waveAt) / 1000)
    if r.wave >= WAVES[cfg.waves] then return finish("won", "All waves are done.") end
    pause()
  end
  if run ~= r then return end
  if r.phase == "break" then vh.task_line("arena", {left = "Arena", mid = "Next wave: " .. r.wave + 1, right = string.format("%d s", math.max(0, (r.breakTill - now) // 1000))})
  else vh.task_line("arena", {left = "Arena", mid = "Wave " .. r.wave, right = string.format("%d left", r.left + #r.foes)}) end
end)
vh.on("player_spawned", function() finish("loaded") end)
vh.on_stop(function() finish("off") arrived() end)

-- ---------------------------------------------------------------- the page
local page = vh.page("Arena")
page:section("Status")
page:status("Now", function() return not run and "not running" or run.phase == "break" and "a break" or "Wave " .. run.wave end)
page:status("Best mark", function() return best.beaten == 0 and "none yet" or string.format("%d waves, %d opponents in %s", best.wave, best.beaten, clock(best.seconds * 1000)) end)
page:action("Start here", start)
page:help("Away from people: a field, a beach or an empty car park. You bring your own weapons.")
page:action("Stop", function() if run then finish("stopped", "You stopped it.") end end)
page:section("A place of your own")
page:action("Remember this place", function()
  local me = S.me()
  if not me then return end
  local p = S.pos(me)
  spot = {x = p.x, y = p.y, z = p.z, name = S.area(p)}
  vh.store.set("place", spot)
  vh.notify("Arena: remembered")
end)
page:action("Show me the way there", function()
  if type(spot) ~= "table" or not tonumber(spot.x) then return vh.notify("Arena: no place is remembered yet") end
  arrived()
  local p = {x = spot.x + 0.0, y = spot.y + 0.0, z = (tonumber(spot.z) or 0) + 0.0}
  way = {at = p, mark = vh.marker_add(p)}
  vh.emit("guide_to", {name = "Arena", x = p.x, y = p.y, z = p.z, from = "Arena"})
end)
page:status("Remembered", function() return type(spot) == "table" and spot.name or "none yet" end)
cfg = page:settings({
  {id = "waves", label = "Waves", section = "Settings", options = {"3", "5", "10", "until I stop"}, default = 2},
  {id = "weapons", label = "Their weapons", options = {"fists", "knives too", "pistols from wave 4"}, default = 1},
  {id = "safe", label = "Stop before I die", default = true, help = "Below a quarter of your health it is over. A single heavy hit can still be too much."},
  {id = "police", label = "No police while it runs", default = true, help = "The most possible stars are held at none, and put back afterwards."},
  {id = "six", label = "Up to six at once", default = false, help = "In testing. The menu's mods share three people; more may cost frames."},
})
