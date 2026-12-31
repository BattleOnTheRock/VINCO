-- Street race outside the game: a town with a grid of streets, a river without a bridge, and rivals.
-- Run: runner.exe tests/street_race_test.lua <folder of the mod>
local folder = arg[1]
local failed, checks = 0, 0
local function expect(ok, what)
  checks = checks + 1
  if not ok then failed = failed + 1 end
  print((ok and "ok    " or "FAIL  ") .. what)
end
local BX, BY, RIVER = 130, 90, 700            -- blocks; no road between x = 700 and x = 1000
local function road(p, small)                 -- nearest point of the nearest street, every 10 m
  local gx, gy = math.floor(p.x / BX + 0.5) * BX, math.floor(p.y / BY + 0.5) * BY
  local x, y, h
  if math.abs(p.x - gx) < math.abs(p.y - gy) then x, y, h = gx, math.floor(p.y / 10 + 0.5) * 10, 0 else x, y, h = math.floor(p.x / 10 + 0.5) * 10, gy, 90 end
  if x > RIVER and x < 1000 then x = x < 850 and 650 or 1040 end
  if small and (math.abs(x) > 150 or math.abs(y) > 150) then return nil end
  return {x = x, y = y, z = 0}, h
end
local function game(cfg, seed, small)
  math.randomseed(seed or 1)
  local g = {now = 1000, me = {x = 3, y = 0, z = 0}, h = 0, speed = 0, incar = true, logs = {}, action = {}, status = {}, saved = {cfg = cfg},
             wallet = 0, spawned = {}, pos = {}, next = 100, tasks = {}, speeds = {}, told = {}, blocked = {}, waits = 0, calls = 0}
  local vh = {}
  local N = {
    ["PLAYER::PLAYER_PED_ID"] = function() return 7 end,
    ["PED::GET_VEHICLE_PED_IS_USING"] = function(p) if p == 7 then return g.incar and 50 or false end return p - 1 end,
    ["ENTITY::GET_ENTITY_COORDS"] = function(e) if e == 50 or e == 7 then return g.me end return g.pos[e] end,
    ["ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND"] = function() return 0 end, ["ENTITY::GET_ENTITY_HEADING"] = function() return math.rad(g.h) end,
    ["ENTITY::GET_ENTITY_SPEED"] = function() return g.speed end, ["VEHICLE::IS_VEHICLE_STOPPED"] = function() return g.speed == 0 end,
    ["ENTITY::DOES_ENTITY_EXIST"] = function() return true end,
    ["TASK::TASK_VEHICLE_DRIVE_TO_COORD"] = function(_, c, to, speed) g.tasks[c], g.speeds[c] = to, speed end,
    ["TASK::SET_DRIVE_TASK_CRUISE_SPEED"] = function(p, speed) g.speeds[p - 1] = speed end,      -- a driver is made right after the car
    ["VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED"] = function(c) return g.most and g.most(c) or 50.0 end,
  }
  vh.native = function(name, ...) if N[name] then return N[name](...) end return false end
  vh.ticks = function() return g.now end
  vh.log = function(t) g.logs[#g.logs + 1] = t end
  vh.notify = function(t) vh.log(t) g.told[#g.told + 1] = {t, g.now} end
  if cfg and cfg.fair then                     -- of the files of the mod only the one that decides how fast somebody is
    vh.read_file = function(name) if name ~= "fair.lua" then return nil end local f = assert(io.open(folder .. "/" .. name, "rb")) local s = f:read("a") f:close() return s end
  end
  dofile((arg[0]:match("^(.*[/\\])") or "") .. "panels_stub.lua")(vh, g)
  vh.units = function() return "metric" end
  vh.road_near = function(p) g.calls = g.calls + 1; return road(p, small) end
  vh.wait = function() g.waits = g.waits + 1; coroutine.yield() end
  vh.after = function(ms, fn)
    if ms > 1000 then return end
    local c = coroutine.create(fn)
    while coroutine.status(c) ~= "dead" do assert(coroutine.resume(c)) end
  end
  vh.cash_add = function(a)
    assert(math.type(a) == "integer" and a >= 1 and a <= 5000, "a pay-in of " .. tostring(a))
    if g.wallet + a > 20000 then return false, "the wallet is full" end
    g.wallet = g.wallet + a
    return true
  end
  for _, f in ipairs({"marker_add", "marker_add_for"}) do vh[f] = function() return 1 end end
  for _, f in ipairs({"marker_name", "marker_colour", "marker_move", "marker_remove", "draw_arrow3d", "draw_rect", "draw_text", "emit", "on", "on_stop", "delete"}) do vh[f] = function() end end
  vh.model_key = function() return 5 end
  vh.find_model = function() return 6 end
  local function spawn(_, at)
    if g.nospawn then return nil end
    g.next = g.next + 1; g.pos[g.next] = at; g.spawned[#g.spawned + 1] = g.next
    return g.next
  end
  vh.spawn_vehicle, vh.spawn_ped = spawn, spawn
  vh.on_frame = function(fn) g.frame = fn end
  vh.store = {get = function(k, d) if g.saved[k] == nil then return d end return g.saved[k] end, set = function(k, v) g.saved[k] = v end}
  vh.page = function()
    local p = {}
    for _, f in ipairs({"section", "help", "info", "clear", "choice", "toggle", "key"}) do p[f] = function() end end
    p.status = function(_, l, fn) g.status[l] = fn end
    p.action = function(_, l, fn) g.action[l] = fn end
    return p
  end
  local f = assert(io.open(folder .. "/main.lua", "rb")); local src = f:read("a"); f:close()
  assert(load(src, "race", "t", setmetatable({vh = vh}, {__index = _G})))()
  function g.said(t) for _, l in ipairs(g.logs) do if l:find(t, 1, true) then return l end end return false end
  function g.track() g.action["Keep the new track"](); return g.saved.tracks and g.saved.tracks[#g.saved.tracks] end
  function g.running() return g.status["Now"]() ~= "No race" end
  function g.drive(speed, rivals, opts)       -- the whole track at that speed, the rivals at theirs
    local t = g.track()
    g.me, g.speed = {x = t.cps[1].x, y = t.cps[1].y, z = 0}, 0
    for _ = 1, 40 do g.now = g.now + 100; g.frame() end
    for i = 2, #t.cps do
      local c = t.cps[i]
      while true do
        local dx, dy = c.x - g.me.x, c.y - g.me.y
        local d = math.sqrt(dx * dx + dy * dy)
        if d < 5 then break end
        local v = opts.pace and opts.pace((i - 2) / (#t.cps - 1)) or speed
        local s = math.min(d, v * 0.1)
        g.h = (math.deg(math.atan(-dx, dy)) + (opts.slip or 0)) % 360
        g.me = {x = g.me.x + dx / d * s, y = g.me.y + dy / d * s, z = 0}
        for car, to in pairs(g.tasks) do
          local q = g.pos[car]
          local ex, ey = to.x - q.x, to.y - q.y
          local e = math.max(0.01, math.sqrt(ex * ex + ey * ey))
          local m = g.blocked[car] and 0 or math.min(e, (opts.own and g.speeds[car] or rivals) * 0.1)      -- own: as fast as the mod tells them
          g.pos[car] = {x = q.x + ex / e * m, y = q.y + ey / e * m, z = 0}
        end
        g.now = g.now + 100
        g.speed = opts.crash and i == 3 and 2 or v
        g.frame()
        if not g.running() then return end
      end
    end
  end
  return g
end
local function cfg(t)
  local c = {laps = 1, size = 2, rivals = 0, length = 2, shape = 2, limit = 2, tasks = false}
  for k, v in pairs(t or {}) do c[k] = v end
  return c
end

-- tracks: 60 of them, both shapes, all lengths
local short, crossed, loops, far, most = 0, 0, 0, 0, 0
local lens = {2000, 4000, 7000}
for seed = 1, 60 do
  local shape, length = seed % 2 + 1, seed % 3 + 1
  local g = game(cfg({shape = shape, length = length}), seed)
  g.action["New track: go"]()
  local t = g.track()
  if not t then
    short = short + 1
    print("  no track, seed " .. seed .. ": " .. tostring(g.logs[#g.logs - 1]))
  else
    local d = 0
    for i = 2, #t.cps do
      local a, b = t.cps[i - 1], t.cps[i]
      local s = math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2)
      d = d + s
      if (a.x < 850) ~= (b.x < 850) then crossed = crossed + 1 end
      if s > 195 then far = far + 1 end
    end
    if d < lens[length] * 0.6 then short = short + 1; print("  short, seed " .. seed .. ": " .. d // 1 .. " m of " .. lens[length]) end
    local a, b = t.cps[1], t.cps[#t.cps]
    if shape == 1 then if a.x == b.x and a.y == b.y then loops = loops + 1 else print("  open loop, seed " .. seed) end end
    most = math.max(most, g.calls / math.max(1, g.waits))
    for _, c in ipairs(t.cps) do assert(c.h and c.h == c.h, "a heading for each arrow") end
  end
end
expect(short == 0, "60 tracks, all long enough")
expect(crossed == 0, "no track jumps over the river")
expect(far == 0, "never more than 195 m to the next arrow")
expect(loops >= 26, "loops close: " .. loops .. " of 30")
expect(most < 25, string.format("at most %.0f road questions a frame", most))
local function shape(seed)
  local g = game(cfg(), seed); g.action["New track: go"]()
  local out = {}
  for i, c in ipairs(g.track().cps) do out[i] = c.x .. "," .. c.y end
  return table.concat(out, " ")
end
expect(shape(5) ~= shape(6), "a different track each time")
local g = game(cfg(), 1, true); g.action["New track: go"](); expect(g.said("no track from here") and not g.running(), "a yard without roads: it says so")
g = game(cfg()); g.incar = false; g.action["New track: go"](); expect(g.said("get into a vehicle"), "on foot: no race")

-- prizes
local function race(c, speed, rivals, opts, seed)
  opts = opts or {}
  local r = game(cfg(c), seed or 3)
  if opts.before then opts.before(r) end
  r.action["New track: go"]()
  r.drive(speed, rivals or 0, opts)
  return r
end
g = race({}, 30); expect(not g.running() and g.wallet == 1000, "alone inside the limit: $" .. g.wallet)
g = race({}, 12); expect(not g.running() and g.wallet == 0 and g.said("No prize"), "too slow: nothing")
g = race({rivals = 5}, 30, 20); expect(g.wallet == 8500 and #g.spawned == 10, "first of six: $7,500 and $1,000 for the time: $" .. g.wallet)
expect(g.said("place 1 of 6"), "place 1 of 6"); expect(g.saved.stats.wins == 1 and g.saved.stats.earned == 8500, "counted")
g = race({rivals = 1}, 30, 20); expect(g.wallet == 2500, "one rival: $1,500 and the time")
g = race({rivals = 5}, 30, 60); expect(g.wallet == 1000 and g.said("place 6 of 6"), "last: only the time")
local least, top = 1e9, 0
for seed = 1, 25 do
  local r = race({rivals = 5, tasks = true}, 40, 20, {slip = 30}, seed)
  top, least = math.max(top, r.wallet), math.min(least, r.wallet)
end
expect(top == 9000 and least == 9000, "25 perfect races: $" .. least .. " to $" .. top)
local missed = 0
for seed = 1, 25 do
  local r = race({tasks = true}, 30, 0, {crash = true}, seed)
  assert(r.wallet <= 1500)
  if r.wallet < 1500 then missed = missed + 1 end
end
expect(missed > 5, "tasks can be missed: " .. missed .. " of 25")
g = race({prizes = false, rivals = 5}, 30, 20); expect(g.wallet == 0, "prize money off")
g = race({rivals = 5}, 30, 20, {before = function(r) r.wallet = 18000 end})
expect(g.wallet == 18000 and g.saved.owed == 8500 and g.said("kept for you"), "a full wallet: the prize is kept")
g.wallet = 0; g.action["Collect prize money"](); expect(g.wallet == 8500 and g.saved.owed == 0, "and collected later")
g = race({rivals = 5}, 30, 20, {before = function(r) r.nospawn = true end}); expect(g.wallet == 1000, "rivals could not be placed: a race alone")
g = game(cfg()); g.action["New track: go"](); g.action["New track: go"](); expect(g.said("a race is on"), "one race at a time")

-- the grid stands behind your car, also when you stop short of the line
g = game(cfg({rivals = 5})); g.action["New track: go"]()
local c = g.track().cps[1]
local h = math.rad(c.h)
g.me = {x = c.x + math.sin(h) * 12, y = c.y - math.cos(h) * 12, z = 0}; g.now = g.now + 400; g.frame()   -- the crew has 300 ms to answer
local near = 99
for _, e in ipairs(g.spawned) do local q = g.pos[e]; near = math.min(near, math.sqrt((q.x - g.me.x) ^ 2 + (q.y - g.me.y) ^ 2)) end
expect(#g.spawned == 10 and near > 6.5, string.format("nearest rival %.1f m away", near))

-- fair opponents: fair.lua alone
local function dice(seed) local s = seed return function() s = (s * 48271) % 2147483647 return s / 2147483647 end end
local f = assert(io.open(folder .. "/fair.lua", "rb")) local FAIR = assert(load(f:read("a"), "=fair"))() f:close()
local SPEED = {24, 34, 46}
local function plans(skill, o, most)            -- 400 drivers -> mean strength, mistakes and seconds at the start, all of them within bounds
  local X, sum, many, react, good = FAIR(dice(7)), 0, 0, 0, true
  for _ = 1, 400 do
    local p = X.car(X.plan({skill = skill, speed = SPEED[skill], pace = o.pace, hard = o.hard, arrows = 34, metres = 4000}), most)
    sum, many, react = sum + p.strength, many + p.many, react + p.react
    good = good and p.strength >= 1 and p.strength <= 100 and p.speed > 5 and p.speed < 60 and p.react >= 150 and p.react <= 1100 and not p.slips[34] and not p.slips[1]
    for i, s in pairs(p.slips) do good = good and not p.slips[i + 1] and s.share > 0.5 and s.share < 0.8 and s.ms >= 1400 and s.ms <= 4000 end
  end
  return sum / 400, many / 400, react / 400, good
end
local r1, m1, a1, g1 = plans(1, {}) local r2, m2, a2, g2 = plans(2, {}) local r3, m3, a3, g3 = plans(3, {})
expect(g1 and g2 and g3, "every plan within its bounds, no mistake at the finish, never two in a row")
expect(r1 + 15 < r2 and r2 + 15 < r3, string.format("strength by difficulty: %.0f, %.0f, %.0f of 100", r1, r2, r3))
expect(m1 > m2 * 1.4 and m2 > m3 * 1.6 and m3 > 0.3, string.format("the weaker the more mistakes in 4 km: %.1f, %.1f, %.1f", m1, m2, m3))
expect(a1 > a2 and a2 > a3, string.format("and the later off the line: %.0f, %.0f, %.0f ms", a1, a2, a3))
expect(plans(2, {pace = 1.04}) > r2 + 2 and plans(2, {pace = 0.96}) < r2 - 2, "a better driver is stronger")
expect(plans(2, {}, 65.0) > r2 + 2 and plans(2, {}, 38.0) < r2 - 2, "a better car too")
expect(plans(2, {}, 0 / 0) == r2 and plans(2, {}, 0) == r2 and plans(2, {}, false) == r2 and plans(2, {}, 1e9) == r2, "a car the game says nonsense of is a usual one")
do                                              -- somebody stands still
  local X = FAIR(dice(1))
  local seen, asked = true, 0
  local function hidden() asked = asked + 1 return not seen end
  local s, got = {passed = 0}, {}
  for t = 0, 60000, 200 do local w = X.stuck(s, t, {x = 5, y = 5}, hidden) if w then got[#got + 1] = w .. " " .. t // 1000 end if w == "out" then break end end
  expect(table.concat(got, ", ") == "again 6, again 12, again 18, again 24, again 30, again 36, again 42, out 45", "in sight: told again, never moved, out after 45 s: " .. table.concat(got, ", "))
  s, got, seen, asked = {passed = 0}, {}, false, 0
  for t = 0, 90000, 200 do local w = X.stuck(s, t, {x = 5, y = 5}, hidden) if w and w ~= "again" then got[#got + 1] = w .. " " .. t // 1000 end if w == "out" then break end end
  expect(table.concat(got, ", ") == "back 20, back 40, out 60" and asked == 2, "out of sight: put back twice, then out: " .. table.concat(got, ", "))
  s, got = {passed = 0}, nil
  for t = 0, 120000, 200 do local w = X.stuck(s, t, {x = t / 50, y = 0}, hidden) if w then got = w .. " " .. t // 1000 break end end
  expect(got == "out 90", "drives and drives and never comes to an arrow: " .. tostring(got))
  local p = X.car(X.plan({skill = 2, speed = 34, arrows = 34, metres = 4000}))
  expect(math.abs(X.time(p, 100000, 4000, 2000) - 200000) < 1 and X.time(p, 100000, 4000, 1000) < X.time(p, 100000, 4000, 1100) and X.time(p, 100, 4000, 4000) < 400000, "the time of somebody still on the way: by their own way so far")
end

-- fair opponents: 200 races, each driven twice by you in the same time, once fast and then slow, once slow and then fast
local function fairRace(seed, pace, more)
  local c = {rivals = 3, length = 1, laps = 1, prizes = false, fair = true, skill = seed % 3 + 1}
  for k, v in pairs(more or {}) do c[k] = v end
  local r = game(cfg(c), seed)
  if more and more.before then more.before(r) end
  r.action["New track: go"]()
  if not r.track() then return end
  r.drive(20, 0, {own = true, pace = pace})
  local go, over, out = nil, nil, {}
  for _, t in ipairs(r.told) do
    if t[1] == "GO!" then go = t[2] end
    local who = t[1]:match("^Street race: (%w+) is through the finish$")
    if who then out[who] = t[2] - go out[#out + 1] = who end
    if t[1]:find("place %d of %d") then over = t[2] - go out.place = tonumber(t[1]:match("place (%d) of")) end
  end
  out.mine, out.strength = over, r.said("strength of 100")
  return out
end
local races, same, honest, placed, alike, apart = 0, 0, 0, {0, 0, 0, 0}, 0, 0
local pulled = 0
for seed = 1, 200 do
  -- half way through you are far ahead in one race and far behind in the other; both take you about the same time
  local mean = SPEED[seed % 3 + 1] * (0.85 + (seed * 7 % 30) / 100)
  local quick, slow = mean * 1.6, mean / (2 - 1 / 1.6)
  local a = fairRace(seed, function(part) return part < 0.5 and quick or slow end)
  local b = fairRace(seed, function(part) return part < 0.5 and slow or quick end)
  if a and b and a.mine and b.mine then
    races = races + 1
    if math.abs(a.mine - b.mine) <= 0.05 * a.mine then alike = alike + 1 end
    local ok = a.strength == b.strength
    for _, who in ipairs(a) do if b[who] and math.abs(a[who] - b[who]) > 200 then ok = false pulled = pulled + 1 end end
    if ok then same = same + 1 end
    for _, x in ipairs({a, b}) do                -- your place is one behind everybody who was through before you: nothing else decides it
      local before = 0
      for _, who in ipairs(x) do if x[who] <= x.mine then before = before + 1 end end
      if x.place == before + 1 then honest = honest + 1 end
      placed[x.place] = placed[x.place] + 1
    end
    -- where the places differ, somebody's time lies between your two times
    local low, high, between = math.min(a.mine, b.mine), math.max(a.mine, b.mine), 0
    for _, x in ipairs({a, b}) do for _, who in ipairs(x) do if x[who] >= low - 200 and x[who] <= high + 200 then between = between + 1 end end end
    if a.place == b.place or between > 0 then apart = apart + 1 end
  end
end
expect(races >= 190 and alike >= races * 0.9, races .. " pairs of races driven, " .. alike .. " of them in nearly the same time")
expect(same == races and pulled == 0, "nobody's time depends on where you were half way: " .. same .. " of " .. races)
expect(honest == races * 2 and apart == races, "your place is decided by your time alone: " .. honest .. " of " .. races * 2)
expect(placed[1] > 20 and placed[4] > 20, "and every place is to be had: " .. table.concat(placed, ", "))

-- fair opponents: what it pays, and somebody who cannot go on
local function paid(skill, place, more)
  local c = {rivals = 2, fair = true, skill = skill, length = 1}
  for k, v in pairs(more or {}) do c[k] = v end
  local r = game(cfg(c), 3)
  r.action["New track: go"]()
  r.drive(30, place == 1 and 5 or 60, {})
  return r.wallet, r
end
expect(paid(1, 1) == 2250 and paid(2, 1) == 3000 and paid(3, 1) == 3750, string.format("first of three: $%d, $%d, $%d by difficulty", paid(1, 1), paid(2, 1), (paid(3, 1))))
expect(paid(1, 1, {limit = 1}) == 2000 and paid(1, 1, {limit = 2}) == 2250, "the time limit pays by how hard it is")
expect(paid(2, 1, {fair = false}) == 4000 and paid(1, 1, {fair = false}) == 4000, "switched off: as before")
do
  local r = game(cfg({rivals = 2, fair = true, length = 1, prizes = false}), 5)
  r.action["New track: go"]()
  local first
  r.drive(8, 0, {own = true, pace = function() if not first and r.spawned[1] then first = r.spawned[1] r.blocked[first] = true end return 8 end})
  local out for _, t in ipairs(r.told) do if t[1]:find("gives up", 1, true) then out = (out or 0) + 1 end end
  expect(out == 1 and r.said("place 2 of 3"), "one stands against a wall: they give up, once, and count as behind you")
end

print((failed == 0 and "PASS: " or "FAIL: ") .. checks .. " checks, " .. failed .. " failed")
if failed > 0 then error("street_race_test failed") end
