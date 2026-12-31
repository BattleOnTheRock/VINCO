-- The gravity gun of the mod Sandbox guns outside the game (plain Lua 5.4): a thing with weight that moves only by the speeds the mod
-- gives it, seen by a camera that turns, at slow and fast frame rates. What the keys and rows do is in the mod's own test.lua.
-- Run: lua tests/sandboxguns_test.lua <mods-builtin/scripts>
local file = assert(io.open(arg[1] .. "/sandbox-guns/main.lua", "rb"))
local source = file:read("a")
file:close()
local failed, checks = 0, 0
local function expect(ok, what)
  checks = checks + 1
  if not ok then failed = failed + 1 end
  print((ok and "ok    " or "FAIL  ") .. what)
end

local EYE = {x = 100, y = -50, z = 12}
local function world(stored)
  local w = {now = 5000, pitch = 0, heading = 0, thing = {x = 100, y = -10, z = 10, vx = 0, vy = 0, vz = 0, there = true}, pushes = 0, fastest = 0, keys = {}, rows = {}, status = {}, notes = {}, log = {}, heard = {}}
  local thing = w.thing
  local answers = {
    ["PLAYER::PLAYER_PED_ID"] = function() return w end,
    ["CAM::GET_GAMEPLAY_CAM_COORD"] = function() return {x = EYE.x, y = EYE.y, z = EYE.z} end,
    ["CAM::GET_GAMEPLAY_CAM_ROT"] = function(order) assert(order == 2, "rotation order 2") return {x = w.pitch, y = 0, z = w.heading} end,
    ["ENTITY::DOES_ENTITY_EXIST"] = function(e) return e.there end,
    ["ENTITY::IS_ENTITY_A_PED"] = function() return false end,
    ["ENTITY::IS_ENTITY_A_VEHICLE"] = function() return true end,
    ["VEHICLE::GET_PED_IN_VEHICLE_SEAT"] = function(_, seat) assert(seat == -1, "the driver's seat") return nil end,
    ["ENTITY::GET_ENTITY_COORDS"] = function(e) return {x = e.x, y = e.y, z = e.z} end,
  }
  local page = {}
  for _, kind in ipairs({"section", "help", "info", "set"}) do page[kind] = function() end end
  function page.status(_, label, fn) w.status[label] = fn end
  function page.action(_, label, fn) w.rows[label] = fn end
  function page.choice(_, label, _, _, fn) w.rows[label] = fn return label end
  function page.key(_, id, _, _, fn) w.keys[id] = fn end
  function page.settings(_, list) local t = {} for _, e in ipairs(list) do t[e.id] = e.default end w.cfg = t return t end
  local vh = {
    page = function() return page end, ticks = function() return w.now end, on_frame = function(fn) w.frame = fn end, on_stop = function(fn) w.stop = fn end,
    notify = function(t) w.notes[#w.notes + 1] = t end, log = function(t) w.log[#w.log + 1] = t end, aimed_entity = function() return w.aim end,
    every = function(_, fn) w.every = fn end, has = function() return false end, emit = function(e) w.sent = e end,
    on = function(name, fn) w.heard[name] = fn end,
    store = {get = function(k, d) if stored and stored[k] ~= nil then return stored[k] end return d end, set = function() end},
    native = function(name, ...) return assert(answers[name], "not expected: " .. name)(...) end,
    throw = function(e, x, y, z)
      local v = math.sqrt(x * x + y * y + z * z)
      assert(v <= 80, "vh.throw takes at most 80 m/s")
      if w.refuse then return false end
      e.vx, e.vy, e.vz, w.pushes, w.last = x, y, z, w.pushes + 1, v
      w.fastest = math.max(w.fastest, v)
      return true
    end,
  }
  assert(load(source, "@sandbox-guns/main.lua", "t", setmetatable({vh = vh}, {__index = _G})))()
  function w.goal()                              -- where it should hang
    local flat, far = math.cos(w.pitch), w.cfg.hold
    return {x = EYE.x - math.sin(w.heading) * flat * far, y = EYE.y + math.cos(w.heading) * flat * far, z = EYE.z + math.sin(w.pitch) * far + .5}
  end
  function w.off() local g = w.goal() return math.sqrt((g.x - thing.x) ^ 2 + (g.y - thing.y) ^ 2 + (g.z - thing.z) ^ 2) end
  function w.run(seconds, fps, each)
    for _ = 1, math.floor(seconds * fps + .5) do
      w.now = w.now + 1000 / fps
      if each then each(1 / fps) end
      w.frame()
      thing.vz = thing.vz - 9.81 / fps           -- it has weight between two pushes
      thing.x, thing.y, thing.z = thing.x + thing.vx / fps, thing.y + thing.vy / fps, thing.z + thing.vz / fps
    end
  end
  return w
end
local function took(stored) local w = world(stored) w.rows.Gun(4) w.aim = w.thing w.keys.use() w.pushes, w.fastest = 0, 0 return w end

do
  local w = took() w.run(1, 30) w.every() expect(w.sent == "guns_free", "while you hold something no gun permit is asked for")
  expect(w.status.Holding() == "A vehicle" and type(w.heard.player_died) == "function" and type(w.heard.player_spawned) == "function", "it holds, and hears when you die and when you are back")
  w.pushes = 0 w.heard.player_died() expect(w.status.Holding() == "nothing" and w.pushes == 1 and w.last < 1, "you die: it is put down, with the smallest push")
  w.pushes = 0 w.run(1, 30) expect(w.pushes == 0, "and nothing carries it any more")
end
local after = {}
for _, fps in ipairs({15, 30, 60, 144}) do
  local w = took()
  w.run(1.4, fps)
  after[#after + 1] = w.off()
  local nearest, worst = w.off(), 0
  w.run(2, fps) w.run(1, fps, function() worst = math.max(worst, w.off()) end)
  expect(worst < .35, string.format("%d frames a second: from 40 m away it comes and hangs still (%.2f m off at most, %.2f m after 1.4 s)", fps, worst, nearest))
  expect(w.fastest <= 30.001, string.format("%d frames a second: never over 30 m/s (%.1f)", fps, w.fastest))
  w.pushes = 0 w.run(2, fps)
  expect(w.pushes >= 16 and w.pushes <= 50, string.format("%d frames a second: %.1f pushes a second", fps, w.pushes / 2))
  worst = 0
  w.run(3, fps, function(dt) w.heading = w.heading + dt * math.pi / 4 worst = math.max(worst, w.off()) end)
  expect(worst < 1.6, string.format("%d frames a second: you turn an eighth of a circle a second, it stays within %.1f m", fps, worst))
  w.heading, w.pitch = w.heading % 1, .5 w.run(2, fps)
  expect(w.off() < .35, string.format("%d frames a second: and comes to rest again (%.2f m)", fps, w.off()))
end
expect(math.max(table.unpack(after)) - math.min(table.unpack(after)) < 1.5, "the way takes as long at 15 frames a second as at 144")

local w = took()
w.now = w.now + 60000 w.frame()                  -- the game stood still for a minute
expect(w.last <= 30.001, "after a long stop: no jump")
w.thing.there = false w.frame()
expect(w.status.Holding() == "nothing", "it is gone: the hand is empty")
w = took() w.refuse = true w.run(.2, 60)
expect(w.status.Holding() == "nothing", "the menu refuses it: the hand is empty")
w = took() w.cfg.power, w.pitch = 75, math.pi / 2 w.keys.use()
expect(w.last > 75 and w.last <= 80 and w.status.Holding() == "nothing", string.format("the longest throw, straight up: %.1f m/s", w.last))
for _, saved in ipairs({9, 2.5, "x"}) do expect(world({["cfg.gun"] = saved}).status.Gun() == "Off", "a saved gun " .. tostring(saved) .. " is none") end
expect(world({cfg = {gun = 4}}).status.Gun() == "Gravity gun", "the gun chosen in a version before cfg.gun")

print(string.format("sandboxguns_test: %s (%d checks, %d failed)", failed == 0 and "PASS" or "FAIL", checks, failed))
os.exit(failed == 0 and 0 or 1)
