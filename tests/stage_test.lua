-- stage.lua outside the game: the days, and where a vehicle begins that is to come to somebody.
--   lua tests/stage_test.lua <a folder with stage.lua>
local folder = arg[1]
local file = assert(io.open(folder .. "/stage.lua", "rb"))
local text = file:read("a")
file:close()
local failed, checks = 0, 0
local function expect(ok, what) checks = checks + 1; if not ok then failed = failed + 1; print("FAIL  " .. what) end end

local clock, roads, logs, camera = {2026, 11, 24, 12, 0}, nil, {}, 0
local time, beats, store, sees = 0, {}, {}, false
local natives = {
  ["CLOCK::GET_CLOCK_YEAR"] = function() return clock[1] end, ["CLOCK::GET_CLOCK_MONTH"] = function() return clock[2] end,
  ["CLOCK::GET_CLOCK_DAY_OF_MONTH"] = function() return clock[3] end, ["CLOCK::GET_CLOCK_HOURS"] = function() return clock[4] end,
  ["CAM::GET_GAMEPLAY_CAM_ROT"] = function() return {x = 0, y = 0, z = camera} end,
}
local vh = {
  native = function(name, ...) return natives[name] and natives[name](...) end, log = function(s) logs[#logs + 1] = s end, ticks = function() return time end,
  on = function() end, every = function(_, fn) beats[#beats + 1] = fn end, on_stop = function() end, emit = function() end, has = function(name) return name ~= "world_to_screen" or sees end, world_to_screen = function() return .5, .5 end,
  store = {get = function(_, d) return d end, set = function(k, v) store[k] = v end}, road_near = function(p) return roads(p) end, joaat = function(s) return s end,
}
local S = load(text, "=stage")()(vh, "test")

local before = S.day()
clock = {2027, 0, 1, 0, 0}
expect(S.day() - before == 8, "from 24 December to 1 January are eight days")

-- Two halves of one road along y, 20 m apart: the right one leads north (0), the left one south (180).
local function halves(p) if p.x >= 0 then return {x = 10, y = p.y, z = 0}, 0 end return {x = -10, y = p.y, z = 0}, 180 end
for turn = 0, 7 do                                -- wherever the camera looks
  camera, roads = turn * math.pi / 4, halves
  local at, way, _, first = S.approach({x = 12, y = 0, z = 0}, 120, 200)
  expect(at and at.x == 10 and at.y < -100 and math.abs(way) < 0.01, "right half: it begins south of you on your half, camera " .. turn)
  at = S.approach({x = -12, y = 0, z = 0}, 120, 200)
  expect(at and at.x == -10 and at.y > 100, "left half: it begins north of you on your half, camera " .. turn)
  local again = first and S.approach({x = 12, y = 0, z = 0}, 120, 200, first)
  expect(again and again.x == -10, "the second try takes the other half, camera " .. turn)
  roads = function(p) return {x = 0, y = p.y, z = 0}, 0 end            -- one road, every point says north
  at = S.approach({x = 3, y = 0, z = 0}, 120, 200)
  expect(at and at.y < -100, "one road: it begins where the lane leads here, camera " .. turn)
  roads = function(p) return {x = 0, y = math.max(p.y, -20), z = 0}, 0 end      -- a dead end: only the wrong side is there
  at = S.approach({x = 3, y = 0, z = 0}, 120, 200)
  expect(at and at.y > 40, "a dead end: better the wrong lane than nobody, camera " .. turn)
end
roads = function() return nil end
expect(S.approach({x = 0, y = 0, z = 0}, 120, 200) == nil, "no road: nothing")

-- Postures: one begins when the game shows it, which may take seconds; one that never comes gives way to its second name.
local ped, shows, after = "somebody", nil, {}                  -- after: posture -> ms until the game shows it, nil: never
local asks, any, wish = {}, false, nil
natives["ENTITY::GET_ENTITY_COORDS"] = function() return {x = 0, y = 0, z = 0} end
local cleared = 0
natives["TASK::CLEAR_PED_TASKS_IMMEDIATELY"] = function() cleared = cleared + 1 end
natives["ENTITY::DOES_ENTITY_EXIST"] = function() return true end
natives["ENTITY::IS_ENTITY_DEAD"] = function() return false end
natives["PED::IS_PED_USING_ANY_SCENARIO"] = function() return any end
natives["TASK::TASK_START_SCENARIO_IN_PLACE_HASH"] = function(_, h) asks[#asks + 1] = h if not wish or wish[1] ~= h then wish = {h, time} end end
natives["PED::IS_PED_USING_SCENARIO_HASH"] = function(_, h) return wish ~= nil and wish[1] == h and after[h] ~= nil and time - wish[2] >= after[h] end
local function pose(name, seconds)                -- the posture that runs in the end, whether one does, after how many ms
  local from, got, ok, at = time, nil, nil, nil
  asks, wish = {}, nil
  S.pose(ped, name, function(n, good) got, ok, at = n, good, time - from end)
  for _ = 1, (seconds or 30) * 10 do time = time + 100 for _, beat in ipairs(beats) do beat() end end
  return got, ok, at
end
after = {stand_armscrossed = 200, stand_sweep_withpushbroom = 4200, stand_wait = 300}
local name, ok, at = pose("arms")
expect(name == "arms" and ok and at < 1500, "a quick one: said at once, " .. tostring(at))
name, ok, at = pose("sweep")
expect(name == "sweep" and ok and at >= 4200 and at < 5200, "a late one is waited for, " .. tostring(at))
expect(store["stage.poses"] == nil, "and does not count as one that fails")
name, ok, at = pose("mop")
expect(name == "wait" and ok and at < 7500, "one that never comes: its second name, " .. tostring(at))
expect(#asks == 3 and asks[1] == asks[2] and asks[3] == "stand_wait", "asked twice, then the second name: " .. table.concat(asks, ", "))
any, sees = true, true
after.stand_sweep_withpushbroom = 8000
name, ok, at = pose("sweep")
expect(name == "sweep" and ok and at >= 8000 and at < 9000, "after another posture it may take nine seconds, " .. tostring(at))
expect(cleared == 0, "before your eyes nothing jumps")
sees = false after.stand_sweep_withpushbroom = 4200
name, ok, at = pose("sweep")
expect(cleared == 1 and name == "sweep" and ok, "where nobody looks the old one ends at once")
any = false pose("mop") pose("mop")
name, ok, at = pose("mop")
expect(name == "wait" and ok and at < 1500 and #asks == 1, "three times nothing: not asked for any more, " .. tostring(at))
name, ok = pose("meditate")
expect(name == "meditate" and ok == false, "no second name: said that it does not run")
print((failed == 0 and "PASS" or "FAIL") .. ": " .. checks .. " checks, " .. failed .. " failed")
if failed > 0 then error("stage_test failed") end
