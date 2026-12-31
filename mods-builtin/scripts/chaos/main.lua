-- Chaos: a tornado, a black hole and a meteor shower, for half a minute each and only when you start them.
--   people  vh.throw, the way the menu's Shockwave does it (never you, the other lead, bodyguards, people in vehicles)
--   cars    SET_ENTITY_VELOCITY on at most 16 vehicles near it; meteors: ADD_EXPLOSION, the grenade the menu uses
--   looks   drawn by the menu (round plates of vh.draw_icon at projected points): the game's own particle names are not known yet
-- It stops at once with "Stop", when the mod is switched off, when you die and when a mission begins (it does not start in one);
-- it never saves, spawns or deletes anything. The storm evening (evening.lua) strings three to five of them together.
-- Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off
-- until you switch it on in MODS > Library. In testing.

local KINDS = {"Tornado", "Black hole", "Meteor shower", "Earthquake"}
local POWER = {{"Mild", 0.6}, {"Strong", 1.0}, {"Extreme", 1.6}}
local old = vh.store.get("cfg", {})
local cfg                                    -- the page's settings
local run                                    -- {kind, power, at = {x,y,z}, till, dir, next, rocks}
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, "chaos")
local F = load(vh.read_file("funnel.lua"), "=funnel")()(vh)      -- its look, shared with Storm season
local evening

local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function stop(text) if run then run = nil; if text then vh.notify(text) end end end
local function mission() return vh.has("mission") and vh.mission() == true end    -- people it needs could be hurt
local nextLook = 0
-- Somebody of the story, a mission or an event is left alone, and so is the car they sit in, at the wheel or not: a push on a car does not go
-- through the menu, and its throw does not spare who belongs to another mod. Asked once for each in a disaster.
local spared = {}
local function spare(e, car, own)            -- own: you sit in it and want it so; then only who drives counts, not your partner beside you
  local k = tostring(e)
  local s = spared[k]
  if s == nil then
    local function story(who) return who ~= nil and who ~= 0 and vh.has("story_person") and vh.story_person(who) == true end
    if car then
      s = false
      for seat = -1, own and -1 or math.min(32, n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", e) or 0) - 1 do s = s or story(n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", e, seat)) end
    else s = story(e) end
    spared[k] = s
  end
  return s
end
local function push(e, x, y, z)              -- somebody the menu calls one of the story is not tried again in this disaster
  local ok, why = vh.throw(e, x, y, z)
  if not ok and why == "story" then spared[tostring(e)] = true end
end
local function start(plan)                    -- plan: one of a storm evening {kind, power, seconds, turn, away}; without it the page's settings
  local p = me()
  if not p or n("ENTITY::IS_ENTITY_DEAD", p) then return end
  if mission() then return vh.notify("Chaos: not in a mission") end
  if n("CAM::IS_SCREEN_FADED_OUT") then return end
  local a, h = pos(p), n("ENTITY::GET_ENTITY_HEADING", p)      -- radians
  local kind, power = plan and plan.kind or cfg.kind, POWER[plan and plan.power or cfg.power][2]
  h = h + (plan and plan.turn or 0)
  local d = kind == 4 and 0 or plan and plan.away or cfg.away
  local at = {x = a.x - math.sin(h) * d, y = a.y + math.cos(h) * d, z = a.z}
  local road = vh.road_near(at)
  if road and math.abs(road.z - a.z) < 15 then at.z = road.z end
  spared = {}
  run = {kind = kind, power = power, at = at, till = vh.ticks() + (plan and plan.seconds or cfg.seconds) * 1000, dir = math.random() * 2 * math.pi, next = 0, rocks = {}, nextRock = 0, last = vh.ticks()}
  vh.notify("Chaos: " .. KINDS[kind])
  vh.emit("chaos_started", {})
  return true
end

-- A parked car sleeps: a jolt of the earthquake left one where it stood (0.00 m, 2026-12-27). So whatever stands still is woken first.
local function shove(v, speed, q)
  if speed < 0.2 then n("PHYSICS::ACTIVATE_PHYSICS", v) end
  n("ENTITY::SET_ENTITY_VELOCITY", v, q)
end
local function pull(now)      -- five times a second: people and cars near the middle
  local power, p, mine = run.power, me(), nil
  mine = p and n("PED::GET_VEHICLE_PED_IS_USING", p, false)
  local c = run.at
  local function speeds(q, near)
    local dx, dy = c.x - q.x, c.y - q.y
    local d = math.max(1.5, math.sqrt(dx * dx + dy * dy))
    if d > near then return end
    local pullIn, round, up
    if run.kind == 1 then pullIn, round, up = 7, 15 * (1 - d / near) + 4, d < 14 and 9 or 3
      if q.z - c.z > 28 then up = -2; pullIn = -8 end           -- thrown out at the top
    else pullIn, round, up = 8 + 14 * (1 - d / near), 3, (c.z + 7 - q.z) * 0.8 end
    dx, dy = dx / d, dy / d
    return (dx * pullIn - dy * round) * power, (dy * pullIn + dx * round) * power, math.max(-10, math.min(12, up)) * power
  end
  for _, e in ipairs(cfg.hits == 3 and vh.nearby_people(110, 20) or {}) do
    if not n("PED::GET_VEHICLE_PED_IS_USING", e, false) then
      local x, y, z = speeds(pos(e), cfg.reach)
      if x and not spare(e) then push(e, x, y, z) end
    end
  end
  for _, v in ipairs(cfg.hits >= 2 and vh.nearby_vehicles(110, 16) or {}) do
    if v ~= mine or cfg.me then
      local x, y, z = speeds(pos(v), cfg.reach + 4)
      if x and not spare(v, true, v == mine) then shove(v, n("ENTITY::GET_ENTITY_SPEED", v) or 0, {x = x * 0.8, y = y * 0.8, z = z * 0.7}) end
    end
  end
end

-- The ground shakes: every 0.7 s a jolt under the cars and, now and then, someone loses their footing.
local function quake(now)
  local power, p = run.power, me()
  local mine = p and n("PED::GET_VEHICLE_PED_IS_USING", p, false)
  local c = pos(p)
  for _, v in ipairs(cfg.hits >= 2 and vh.nearby_vehicles(math.min(120, cfg.reach * 3), 16) or {}) do
    if (v ~= mine or cfg.me) and not spare(v, true, v == mine) then
      local sp, h = n("ENTITY::GET_ENTITY_SPEED", v), n("ENTITY::GET_ENTITY_HEADING", v)
      local q = {x = -math.sin(h) * sp, y = math.cos(h) * sp, z = 0}      -- it keeps rolling the way it faces
      shove(v, sp, {x = q.x + (math.random() - 0.5) * 3 * power, y = q.y + (math.random() - 0.5) * 3 * power, z = q.z + (1 + math.random() * 1.6) * power})
    end
  end
  for _, e in ipairs(cfg.hits == 3 and vh.nearby_people(cfg.reach * 2, 20) or {}) do
    if math.random() < 0.25 * power and not n("PED::GET_VEHICLE_PED_IS_USING", e, false) and not spare(e) then push(e, (math.random() - 0.5) * 3, (math.random() - 0.5) * 3, 1.5) end
  end
  run.dust = {}
  for i = 1, 10 do
    local a, r = math.random() * 6.28, 4 + math.random() * 25
    run.dust[i] = {x = c.x + math.cos(a) * r, y = c.y + math.sin(a) * r, z = c.z - 0.6, born = now}
  end
end

local function spares(r)                      -- a meteor that may hurt nobody: with "only the look" always, with "cars only" beside people
  if cfg.hits == 3 then return false end
  if cfg.hits == 1 then return true end
  for _, e in ipairs(vh.nearby_people(110, 24)) do local q = pos(e) if (q.x - r.x) ^ 2 + (q.y - r.y) ^ 2 < 144 then return true end end
  return false
end
local function look(now)
  local c, t = run.at, now / 1000
  vh.draw_as("effect")                       -- part of the world: it does not fade as a display does
  if run.kind ~= 1 then F.lens(c) end
  if run.kind == 1 then
    F.tornado(c, t)
  elseif run.kind == 2 then
    local eye = F.eye()
    local far = (c.x - eye.x) ^ 2 + (c.y - eye.y) ^ 2
    local function swirl(behind)                              -- what falls in: behind the core first, then before it
      for i = 0, 119 do
        local r = 1.6 + 7.4 * ((i * 0.37 - t * 0.55) % 1)
        local a = i * 1.9 + t * 3 + 6 / (r + 1)
        local x, y = c.x + math.cos(a) * r, c.y + math.sin(a) * r
        if ((x - eye.x) ^ 2 + (y - eye.y) ^ 2 > far) == behind then
          F.puff(x, y, c.z + 7 + math.sin(a) * r * 0.3, 0.45 + r * 0.05, (i % 3 == 0 and 0xFF6B2B00 or 0xB04DFF00) + math.floor(150 * math.min(1, (9 - r) / 3)))
        end
      end
    end
    swirl(true)
    local sx, sy, m = F.spot(c.x, c.y, c.z + 7)
    if sx then
      for i = 0, 7 do F.disc(sx, sy, (6.2 - i * 0.24) * m, 0xFF7A3A16) end      -- the ring of light, brighter towards the core
      for i = 0, 5 do F.disc(sx, sy, (4.3 - i * 0.12) * m, 0x00000060) end      -- and the core
    end
    swirl(false)
  end
  for _, d in ipairs(run.dust or {}) do
    local k = (now - d.born) / 1200
    if k < 1 then F.puff(d.x, d.y, d.z + k * 2.5, 2 + k * 3, 0x9A8A7000 + math.floor(40 * (1 - k)), 3) end
  end
  for _, r in ipairs(run.rocks) do
    local k = (now - r.born) / 1600
    for i = 0, 7 do
      local b = math.max(0, k - i * 0.035)
      F.puff(r.x + (1 - b) * 50, r.y + (1 - b) * 35, r.z + (1 - b) * 110, 3.2 - i * 0.3, i < 2 and 0xFFF1C0F0 or 0xFF7A2A90)
    end
  end
end

vh.on_frame(function()
  if not run then return end
  local now = vh.ticks()
  local p = me()
  if not p or n("ENTITY::IS_ENTITY_DEAD", p) or n("CAM::IS_SCREEN_FADED_OUT") then return stop() end
  if now > run.till and #run.rocks == 0 then return stop(not evening.running() and "Chaos: it is over" or nil) end
  if now >= nextLook then
    nextLook = now + 500
    if mission() then return stop("Chaos: a mission begins, it is over") end
  end
  if run.kind == 1 then                                       -- it wanders, 4 m a second
    local dt = math.min(0.3, (now - run.last) / 1000)
    run.dir = run.dir + (math.random() - 0.5) * 0.12
    run.at.x, run.at.y = run.at.x + math.cos(run.dir) * 4 * dt, run.at.y + math.sin(run.dir) * 4 * dt
  end
  run.last = now
  if run.kind < 3 and now >= run.next then run.next = now + 200; pull(now) end
  if run.kind == 4 and now >= run.next then run.next = now + 700; quake(now) end
  if run.kind == 3 then
    if now >= run.nextRock and now < run.till then
      run.nextRock = now + math.floor(1400 / run.power)
      local a, d = math.random() * 2 * math.pi, math.random() * 40
      local r = {x = run.at.x + math.cos(a) * d, y = run.at.y + math.sin(a) * d, z = run.at.z, born = now}
      local road = vh.road_near(r)
      if road and math.abs(road.z - r.z) < 12 then r.z = road.z end
      local my = pos(p)
      if cfg.me or math.sqrt((r.x - my.x) ^ 2 + (r.y - my.y) ^ 2) > 16 then run.rocks[#run.rocks + 1] = r end
    end
    for i = #run.rocks, 1, -1 do
      local r = run.rocks[i]
      if now - r.born >= 1600 then
        table.remove(run.rocks, i)
        if spares(r) then
          run.dust = run.dust or {}
          if #run.dust > 20 then table.remove(run.dust, 1) end
          run.dust[#run.dust + 1] = {x = r.x, y = r.y, z = r.z, born = now}
        else n("FIRE::ADD_EXPLOSION", {x = r.x, y = r.y, z = r.z + 0.3}, 0, run.power, true, false, 0.8) end
      end
    end
  end
  if run then look(now) end
end)
vh.every(3000, function() if (run or evening.running()) and not mission() then vh.emit("guns_free", {from = "chaos"}) end end)      -- nobody asks for a gun permit in a storm
vh.on("player_died", function() if evening.running() then evening.finish("died") end stop() end)
-- A load or the other one of the two: a single disaster went on where the last body stood when no black screen came with it.
vh.on("player_spawned", function() evening.finish("loaded") stop() end)
vh.on_stop(function() evening.finish("off") stop() end)
evening = load(vh.read_file("evening.lua"), "=evening")()(vh, S, {start = start, stop = function() stop() end, running = function() return run ~= nil end,
  cfg = function() return cfg end, log = function(...) vh.log("chaos: " .. string.format(...)) end, names = KINDS})
vh.every(500, function()
  if not evening.running() or vh.paused() then return end
  if mission() then return evening.finish("mission") end
  evening.tick(vh.ticks())
end)

local page = vh.page("Chaos")
page:section("Status")
page:status("Now", function() return run and string.format("%s, %d s left", KINDS[run.kind], math.max(0, (run.till - vh.ticks()) // 1000)) or "All quiet" end)
page:section("Disaster")
page:action("Start it", start)
page:help("Not in a mission, and it ends when one begins. Explosions can bring the police.")
page:action("Surprise me", function()
  local shown = cfg.kind                       -- the page goes on showing your own choice, and Start it starts that
  cfg.kind = math.random(#KINDS)
  start()
  cfg.kind = shown
end)
page:action("Stop", function() if evening.running() then evening.finish("stopped") else stop("Chaos: stopped") end end)
page:section("Storm evening")
page:action("Start the storm evening", function() if mission() then vh.notify("Chaos: not in a mission") else evening.start(cfg.number) end end)
page:help("Three to five disasters with pauses, each announced. 100 points for each minute, 50 for each one you get through; half of that while you are left alone.")
page:action("Roll another number", function() cfg.number = math.random(99) vh.notify("Chaos: storm evening " .. cfg.number) end)
page:status("Points", function() return evening.running() and tostring(evening.points()) or "-" end)
page:status("Best storm evening", function() local b = evening.best() return b.points == 0 and "none yet" or string.format("%d points, number %d", b.points, b.number) end)
local names = {}
for i, x in ipairs(POWER) do names[i] = x[1] end
cfg = page:settings({
  {id = "kind", label = "What", section = "Settings", options = KINDS, default = 1, was = old.kind, help = "Tornado: wanders and throws people and cars about. Black hole: pulls them in. Meteor shower: explosions. Earthquake: the ground jolts around you."},
  {id = "power", label = "Power", options = names, default = 2, was = old.power},
  {id = "seconds", label = "How long", min = 10, max = 120, step = 10, default = 30, was = old.seconds, unit = "s"},
  {id = "reach", label = "Reach", min = 15, max = 60, step = 5, default = 32, unit = "m"},
  {id = "away", label = "Starts in front of me", min = 20, max = 120, step = 10, default = 60, unit = "m"},
  {id = "me", label = "My car and I are not safe", default = false, was = old.me},
  {id = "hits", label = "What it moves", options = {"only the look", "cars only", "cars and people"}, default = 3, help = "Cars only: people are not thrown about, and no meteor strikes beside them."},
  {id = "number", label = "Number of the storm evening", min = 1, max = 99, step = 1, default = 7, help = "The same number brings the same evening again."},
})
page:section("Keys")
-- In a storm evening the key ends the evening, as "Stop" does: ending only the one that runs counted it as got through, 50 points each.
page:key("go", "Start / stop it", nil, function() if evening.running() then evening.finish("stopped") elseif run then stop("Chaos: stopped") else start() end end)
