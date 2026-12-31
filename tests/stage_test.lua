-- stage.lua outside the game: the days, and where a vehicle begins that is to come to somebody.
--   lua tests/stage_test.lua <a folder with stage.lua>
local folder = arg[1]
local file = assert(io.open(folder .. "/stage.lua", "rb"))
local text = file:read("a")
file:close()
local failed, checks = 0, 0
local function expect(ok, what) checks = checks + 1; if not ok then failed = failed + 1; print("FAIL  " .. what) end end

local clock, roads, logs, camera = {2026, 11, 24, 12, 0}, nil, {}, 0
local stops, cars = {}, {}                          -- cars: what stands on the road
local time, beats, store, sees = 0, {}, {}, false
local hears, sent, later = {}, {}, {}
local natives = {
  ["CLOCK::GET_CLOCK_YEAR"] = function() return clock[1] end, ["CLOCK::GET_CLOCK_MONTH"] = function() return clock[2] end,
  ["CLOCK::GET_CLOCK_DAY_OF_MONTH"] = function() return clock[3] end, ["CLOCK::GET_CLOCK_HOURS"] = function() return clock[4] end,
  ["CAM::GET_GAMEPLAY_CAM_ROT"] = function() return {x = 0, y = 0, z = camera} end,
}
local vh = {
  native = function(name, ...) return natives[name] and natives[name](...) end, log = function(s) logs[#logs + 1] = s end, ticks = function() return time end,
  on = function(name, fn) hears[name] = hears[name] or {} table.insert(hears[name], fn) end, every = function(_, fn) beats[#beats + 1] = fn end, on_stop = function(fn) stops[#stops + 1] = fn end, emit = function(name, v) sent[#sent + 1] = {name, v} end, paused = function() return false end, has = function(name) return name ~= "world_to_screen" or sees end, world_to_screen = function() return .5, .5 end,
  store = {get = function(_, d) return d end, set = function(k, v) store[k] = v end}, road_near = function(p) return roads(p) end, joaat = function(s) return s end,
  nearby_vehicles = function() return cars end,
}
local S = load(text, "=stage")()(vh, "test")

local before = S.day()
clock = {2027, 0, 1, 0, 0}
expect(S.day() - before == 8, "from 24 December to 1 January are eight days")

local function begin(...) time = time + 30000 return S.approach(...) end      -- a place is kept free for 20 s: every one of these comes later
-- Two halves of one road along y, 20 m apart: the right one leads north (0), the left one south (180).
local function halves(p) if p.x >= 0 then return {x = 10, y = p.y, z = 0}, 0 end return {x = -10, y = p.y, z = 0}, 180 end
for turn = 0, 7 do                                -- wherever the camera looks
  camera, roads = turn * math.pi / 4, halves
  local at, way, _, first = begin({x = 12, y = 0, z = 0}, 120, 200)
  expect(at and at.x == 10 and at.y < -100 and math.abs(way) < 0.01, "right half: it begins south of you on your half, camera " .. turn)
  at = begin({x = -12, y = 0, z = 0}, 120, 200)
  expect(at and at.x == -10 and at.y > 100, "left half: it begins north of you on your half, camera " .. turn)
  local again = first and begin({x = 12, y = 0, z = 0}, 120, 200, first)
  expect(again and again.x == -10, "the second try takes the other half, camera " .. turn)
  roads = function(p) return {x = 0, y = p.y, z = 0}, 0 end            -- one road, every point says north
  at = begin({x = 3, y = 0, z = 0}, 120, 200)
  expect(at and at.y < -100, "one road: it begins where the lane leads here, camera " .. turn)
  roads = function(p) return {x = 0, y = math.max(p.y, -20), z = 0}, 0 end      -- a dead end: only the wrong side is there
  at = begin({x = 3, y = 0, z = 0}, 120, 200)
  expect(at and at.y > 40, "a dead end: better the wrong lane than nobody, camera " .. turn)
end
camera, roads = 0, halves
local here = {x = 12, y = 0, z = 0}
local one, two = begin(here, 120, 200), S.approach(here, 120, 200)
expect(one and two and S.far(one, two) >= 12 and two.x == one.x, "two at once: not on one point, in the same lane")
time = time + 30000
natives["ENTITY::DOES_ENTITY_EXIST"] = function() return true end
natives["ENTITY::GET_ENTITY_COORDS"] = function(v) return v.at end
cars = {{at = {x = one.x, y = one.y, z = 0}}}
two = S.approach(here, 120, 200)
expect(two and S.far(two, one) >= 12, "a vehicle stands there: beside it, not in it")
cars, time = {}, time + 30000
two = S.approach(here, 120, 200)
expect(two and S.far(two, one) < 1, "it has gone: the first place again")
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
-- Who has a passer-by, and when you want to be left alone.
vh.after = function(_, fn) later[#later + 1] = fn end
local function say(event, v) for _, fn in ipairs(hears[event] or {}) do fn(v and event, v) end end
local function pass(seconds) for _ = 1, seconds do time = time + 1000 for _, beat in ipairs(beats) do beat() end end end
local function held() local c, on = 0, nil for _, e in ipairs(sent) do if e[1] == "person_held" then c, on = c + 1, e[2].on end end return c, on end
natives["PLAYER::PLAYER_PED_ID"] = function() return "you" end
natives["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return 0 end
natives["PED::GET_VEHICLE_PED_IS_USING"] = function() return nil end
vh.has = function() return false end
expect(S.mayCall() and S.engaged() == nil, "nothing is on: somebody may come")
say("job_on", {from = "taxi", id = "shift", on = true}) expect(S.engaged() == "work" and not S.mayCall(), "not in a shift")
say("job_on", {from = "taxi", id = "shift", on = false}) expect(S.mayCall(), "after it")
say("job_on", {from = "test", id = "own", on = true}) expect(S.engaged() == nil, "its own job is no hindrance")
say("custody", {on = true}) expect(S.engaged() == "custody", "not in a cell") say("custody", {on = false})
say("hospital_state", {who = "someone", state = "waiting"}) expect(S.engaged() == nil, "another patient is not you")
say("hospital_state", {who = "player", state = "waiting"}) expect(S.engaged() == "hospital", "not in a hospital bed")
say("hospital_state", {who = "player", state = "treated"}) expect(S.engaged() == nil, "treated: up again")
say("job_on", {from = "taxi", id = "shift", on = true}) time = time + 3700000 expect(S.engaged() == nil, "a mod that ended in its shift does not hold you for ever")
sent = {} S.claim("anna") local c, on = held() expect(c == 1 and on == true, "a claim is said at once")
pass(45) c = held() expect(c == 3, "and again every twenty seconds, " .. c)
S.claim("anna", false) c, on = held() expect(on == false, "and the end") sent = {} S.claim("anna", false) expect(held() == 0, "the end only once")
say("person_held", {who = "ben", from = "other", on = true}) expect(S.taken("ben") and not S.borrow("ben"), "another mod has them")
time = time + 61000 expect(not S.taken("ben"), "a minute without a word: free again")
say("person_held", {who = "ben", from = "test", on = true}) expect(not S.taken("ben"), "its own word is not another's")
local wander = 0 natives["TASK::TASK_WANDER_STANDARD"] = function() wander = wander + 1 end
sent = {} expect(S.borrow("carla", nil, 5000) and not S.borrow("carla"), "borrowed once") pass(3) expect(wander == 0, "they stay") pass(4) c, on = held() expect(wander == 1 and on == false, "and walk on by themselves")
say("job_on", {from = "taxi", id = "shift", on = true}) say("hospital_state", {who = "player", state = "bed"}) expect(S.engaged() == "hospital" and S.working() == "taxi", "in a hospital bed the job of another mod is still seen")
say("hospital_state", {who = "player", state = "over"}) say("custody", {on = true}) expect(S.engaged() == "custody" and S.working() == "taxi", "in a cell, too") say("custody", {on = false})
say("job_on", {from = "taxi", id = "shift", on = false}) expect(S.engaged() == nil and S.working() == nil, "the job is over: your own master")
local shown = {} natives["ENTITY::SET_ENTITY_VISIBLE"] = function(e, on) shown[#shown + 1] = {e, on} end vh.release = function() end vh.delete = function() end
S.leave({ped = "dora", hidden = true}, "over", "stay") expect(#shown == 1 and shown[1][1] == "dora" and shown[1][2] == true, "somebody hidden is seen again before the game gets them back")
S.leave({ped = "emil"}, "over", "stay") S.leave({ped = "fred", hidden = true}, "over", "now") expect(#shown == 1, "nobody else is asked for it, and not who goes at once")
-- who is played, how long nobody played them, why not now, and a posture of your own
local you, name = "you-ped", "player_zero_jason" natives["PLAYER::PLAYER_PED_ID"] = function() return you end vh.model_key = function() return 7 end vh.model_name = function() return name end
expect(S.who() == "jason", "Jason") name = "player_one_lucia" expect(S.who() == "lucia", "Lucia") name = "a_costume" expect(S.who() == "you", "a costume") you = nil expect(S.who() == nil, "nobody there") you = "you-ped"
local kept = {} expect(S.away(kept) == 0 and kept.on == S.day(), "the first look: no day away") kept.on = S.day() - 8 expect(S.away(kept) == 8 and S.away(kept) == 0, "eight days, told once")
kept.on = S.day() + 3 expect(S.away(kept) == 0 and kept.on == S.day(), "an older save: none")
local stars, halted, task, dead = 0, false, false, false
vh.paused = function() return halted end vh.has = function() return true end vh.mission = function() return task end
natives["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return stars end natives["ENTITY::IS_ENTITY_DEAD"] = function() return dead end
expect(S.whyNot() == nil and S.free(), "free: no reason") stars = 2 expect(S.whyNot() == "Not with the police behind you" and not S.free(), "stars") task = nil expect(S.whyNot() == "Not during a mission", "a mission, or nobody knows")
dead = true expect(S.whyNot() == "Not while you are down", "down") halted = true expect(S.whyNot() == "Not just now", "a pause") stars, halted, task, dead = 0, false, false, false
say("custody", {on = true}) time = time + 19000 expect(S.engaged() == "custody", "in a cell") say("custody", {on = true}) time = time + 19000 expect(S.engaged() == "custody", "Prison says it again")
time = time + 2000 expect(S.engaged() == nil, "a Prison that ended in the middle does not hold you for ever")
local ended = 0 natives["TASK::CLEAR_PED_TASKS"] = function(p) if p == you then ended = ended + 1 end end S.runs = function() return true end
for _, fn in ipairs(stops) do fn() end expect(ended == 0, "a mod that stops leaves you alone") S.pose(you, "arms") for _, fn in ipairs(stops) do fn() end expect(ended == 1, "and lets you out of a posture it put you into")
S.pose(you, "arms") S.still(you) ended = 0 for _, fn in ipairs(stops) do fn() end expect(ended == 0, "not when it has ended already")
print((failed == 0 and "PASS" or "FAIL") .. ": " .. checks .. " checks, " .. failed .. " failed")
if failed > 0 then error("stage_test failed") end
