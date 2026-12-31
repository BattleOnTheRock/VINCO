-- A place that is closed off, with everybody who has to do with it: City services, Crime scene, Firefights, City news, Hospital and Cases as whole
-- mods on one clock and one bus of events (tests/justice_host.lua), in a small world: one straight road, vehicles and people who are where they
-- were sent at once. What each part says to the other is what this test is about; how it looks only the game can show.
-- Run: runner.exe tests/closed_off_test.lua <the better-life folder>
local folder = arg[1]
local host = dofile((arg[0]:match("^(.*[/\\])") or "") .. "justice_host.lua")
local failed, checks, title = 0, 0, ""
local LOUD = os.getenv("SCENE_LOG")
local W, G
local function expect(ok, what, more)
  checks = checks + 1
  if ok then return true end
  failed = failed + 1
  print("FAIL  " .. title .. ": " .. what .. (more ~= nil and " - " .. tostring(more) or ""))
  if LOUD then for i = math.max(1, #W.logs - tonumber(LOUD)), #W.logs do print("      " .. W.logs[i]:sub(1, 260)) end os.exit(1) end
  return false
end
local ME = 7
local function copy(p) return {x = p.x, y = p.y, z = p.z} end
local function world(o)                          -- G: who and what there is, and where
  G = {at = {}, sits = {}, seats = {}, kind = {}, pose = {}, dead = {}, hp = {}, ours = {}, no = 1000, threads = {}, gone = 0}
  local function add(kind, p) G.no = G.no + 1 G.at[G.no], G.kind[G.no] = copy(p), kind return G.no end
  G.add = add
  local function where(e) if e == ME then return W and copy(W.at) or {x = 0, y = 0, z = 10} end local c = G.sits[e] return copy(c and G.at[c] or G.at[e] or {x = 9999, y = 9999, z = 0}) end
  local N = {}
  N["ENTITY::DOES_ENTITY_EXIST"] = function(e) return e == ME or G.at[e] ~= nil end
  N["ENTITY::IS_ENTITY_DEAD"] = function(e) return G.dead[e] == true end
  N["ENTITY::GET_ENTITY_COORDS"] = where
  N["ENTITY::SET_ENTITY_COORDS"] = function(e, p) if e == ME then W.at = copy(p) else G.at[e] = copy(p) end end
  N["ENTITY::GET_ENTITY_HEALTH"] = function(e) return G.hp[e] or 200 end
  N["PED::GET_VEHICLE_PED_IS_USING"] = function(e) return G.sits[e] end
  N["PED::IS_PED_ON_FOOT"] = function(e) return G.sits[e] == nil end
  N["PED::SET_PED_INTO_VEHICLE"] = function(p, c) G.sits[p] = c end
  N["VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS"] = function() return 3 end
  N["VEHICLE::GET_PED_IN_VEHICLE_SEAT"] = function(c) for p, v in pairs(G.sits) do if v == c then return p end end end
  N["TASK::TASK_VEHICLE_DRIVE_TO_COORD"] = function(_, c, p) if G.at[c] then G.at[c] = copy(p) end end
  N["TASK::TASK_LEAVE_ANY_VEHICLE"] = function(p) local c = G.sits[p] G.sits[p] = nil if c then G.at[p] = copy(G.at[c]) end end
  N["TASK::TASK_ENTER_VEHICLE"] = function(p, c) G.sits[p] = c end
  N["TASK::TASK_GO_TO_COORD_ANY_MEANS"] = function(p, to) if G.at[p] then G.at[p] = copy(to) end end
  N["TASK::TASK_GO_TO_ENTITY"] = function(p, e) if G.at[p] then G.at[p] = where(e) end end
  N["TASK::TASK_START_SCENARIO_IN_PLACE_HASH"] = function(p, h) G.pose[p] = h end
  N["PED::IS_PED_USING_SCENARIO_HASH"] = function(p, h) return G.pose[p] == h end
  N["PED::IS_PED_HUMAN"] = function(e) return e == ME or G.kind[e] == "ped" end
  N["PATHFIND::IS_POINT_ON_ROAD"] = function(p) return math.abs(p.x) <= 4 end
  N["ENTITY::SET_ENTITY_AS_MISSION_ENTITY"] = function(e) G.ours[e] = true end
  N["ENTITY::IS_ENTITY_A_MISSION_ENTITY"] = function(e) return G.ours[e] == true end
  local function near(kind) return function(r, most)
    local l, me = {}, where(ME)
    for e, k in pairs(G.kind) do if k == kind and G.at[e] and not G.dead[e] then local p = where(e) local d = math.sqrt((p.x - me.x) ^ 2 + (p.y - me.y) ^ 2) if d <= (r or 50) then l[#l + 1] = {e, d} end end end
    table.sort(l, function(a, b) return a[2] < b[2] end)
    local out = {} for i = 1, math.min(#l, most or 32) do out[i] = l[i][1] end
    return out
  end end
  local function wake(t)                         -- vh.wait inside vh.after, as the game does it
    local ok, ms = coroutine.resume(t.co)
    assert(ok, t.id .. " (after): " .. tostring(ms))
    if coroutine.status(t.co) ~= "dead" then t.at = W.ticks + (ms or 0) G.threads[#G.threads + 1] = t end
  end
  function G.step()
    local list = G.threads
    G.threads = {}
    for _, t in ipairs(list) do if not t.dead and W.ticks >= t.at then wake(t) elseif not t.dead then G.threads[#G.threads + 1] = t end end
  end
  return host(folder, {parts = o.parts or {"city-services", "crime-scene", "firefights", "news", "hospital"}, seed = o.seed or 3, natives = N, folder = {cases = "../cases", firefights = "../firefights"}, cfg = o.cfg or {["crime-scene"] = {minutes = 2, trouble = 0}}, vh = function(vh, id)
    vh.after = function(ms, fn) local t = {co = coroutine.create(fn), at = (W and W.ticks or 0) + ms, id = id} G.threads[#G.threads + 1] = t return t end
    vh.wait = function(ms) coroutine.yield(ms) end
    vh.find_model = function(name) return vh.joaat(name) end
    vh.spawn_vehicle = function(_, p) return add("car", p) end
    vh.spawn_ped = function(_, p) return add("ped", p) end
    vh.spawn_object = function(_, p) return add("thing", p) end
    vh.delete = function(e) G.at[e], G.sits[e] = nil, nil G.gone = G.gone + 1 return true end
    vh.release = vh.delete
    vh.nearby_people, vh.nearby_vehicles = near("ped"), near("car")
    vh.world_to_screen = function() return nil end
    vh.story_person = function() return false end
    vh.road_near = function(p) return {x = 0, y = p.y, z = 5}, 0 end
    vh.say = function() return true end
    vh.hold_lights = function(l) G.lights = l return true end
    vh.outfit = function() return {mask = false} end
    vh.places_near = function() return {} end
  end})
end
local kept = {}                                  -- event -> all of them, in their order
local function start(name, o)
  title, kept, W = name, {}, nil
  local bus = {parts = 0}
  W = world(o or {})
  W.at = {x = 14, y = -8, z = 5}
  local ear = W.part["crime-scene"] or W.part.news      -- one more pair of ears, behind those of a part
  for _, e in ipairs({"crime_scene", "crime_scene_ask", "service_ask", "service_state", "service_at", "service_order", "road_closed", "news", "crime_scene_find", "hospital_state", "fight_over", "crime_scene_result"}) do
    kept[e] = {}
    ear.on[e] = ear.on[e] or {}
    table.insert(ear.on[e], function(_, v) table.insert(kept[e], v) end)
  end
  return bus
end
local function go(seconds, stop)
  for i = 1, seconds * 4 do
    if stop and stop() then return true end
    W.beat(250) G.step()
    if i % 8 == 0 then W.minute = W.minute + 1 end
  end
  return stop and stop() and true or false
end
local function last(e) return kept[e][#kept[e]] or {} end
local function had(e, key, value) for _, v in ipairs(kept[e]) do if v[key] == value then return v end end end
local function calm() return expect(W.errors == 0, "no part fell over", W.firstError) end

local function ask()                             -- the words with which Firefights asks for it: close() of its after.lua
  local f = W.need("firefights", "nerves").H.after.finish
  for i = 1, 60 do local name, v = debug.getupvalue(f, i) if name == "close" then return v end if not name then error("firefights/after.lua has no close") end end
end

-- ---------------------------------------------------------------- a gunfight, from the last shot to the open road
start("a fight with two dead")
for i = 1, 6 do G.add("ped", {x = 18 + i, y = 12 + i, z = 5}) end
local close = ask()
close("shooting", {x = 1, y = 0, z = 5}, 2, 1)
go(1)
expect(#kept.crime_scene_ask == 1, "Firefights asks once", #kept.crime_scene_ask)
expect(had("crime_scene", "state", "closing"), "Crime scene takes it", last("crime_scene").state .. " " .. tostring(last("crime_scene").why))
expect(had("service_ask", "kind", "cordon"), "and asks for officers")
expect(go(60, function() return had("crime_scene", "state", "closed") end), "City services sends them and the place is closed", last("crime_scene").state)
expect(#kept.road_closed >= 1 and kept.road_closed[1].on == true, "the road is closed", #kept.road_closed)
local barriers = 0 for _, k in pairs(G.kind) do if k == "thing" then barriers = barriers + 1 end end
expect(barriers >= 6, "barriers stand", barriers)
expect(go(120, function() return had("service_ask", "kind", "forensics") end), "forensics is asked for")
expect(go(200, function() return #kept.crime_scene_find >= 1 end), "and finds something")
expect(go(400, function() return had("crime_scene", "state", "over") end), "the place opens again", last("crime_scene").state)
go(30)
local left = 0 for e, k in pairs(G.kind) do if k == "thing" and G.at[e] then left = left + 1 end end
expect(left <= 6, "the barriers are gone, only flowers may stay", left)
local there = 0 for _, v in ipairs(kept.service_at) do if v.ok and v.key then there = there + 1 end end
expect(there >= 4, "the people are told to have arrived where they were sent", there)
local sent, cars = 0, 0 for _, v in ipairs(kept.service_state) do if v.state == "gone" then sent = sent + 1 end end
for e, k in pairs(G.kind) do if k == "car" and G.at[e] then cars = cars + 1 end end
expect(sent >= 3 and cars == 0, "officers, forensics and press were sent home, no vehicle stays", sent .. " gone, " .. cars .. " vehicles")
expect(last("road_closed").on == false, "the road is open", last("road_closed").on)
expect(table.concat(W.logs, "\n"):find(" 0 cars turned", 1, true) ~= nil, "the cars of the services were not sent away")
expect(W.logs and #kept.news >= 0 and table.concat(W.logs, "\n"):find("news ", 1, true) ~= nil, "City news heard of it")
calm()

-- ---------------------------------------------------------------- the same place, told by three
start("one place, told by three")
W.emit("crime_scene_ask", {id = "a", from = "cases", kind = "assault", at = {x = 1, y = 0, z = 5}, dead = 0, hurt = 2, mine = false})
go(2)
close = ask()
close("murder", {x = 6, y = 4, z = 5}, 1, 0)
go(2)
local n = 0 for _, v in ipairs(kept.service_ask) do if v.kind == "cordon" then n = n + 1 end end
expect(n == 1, "one patrol car, not two", n)
expect(last("crime_scene").dead == 1 and last("crime_scene").hurt == 2, "the worse of both counts", tostring(last("crime_scene").dead) .. " dead, " .. tostring(last("crime_scene").hurt) .. " hurt")
calm()

-- ---------------------------------------------------------------- without the others
start("nobody closes it off: City services is off", {parts = {"crime-scene", "firefights", "news"}})
close = ask()
close("shooting", {x = 1, y = 0, z = 5}, 1, 0)
go(20)
expect(last("crime_scene").state == "none", "it says so", tostring(last("crime_scene").state) .. ", " .. tostring(last("crime_scene").why))
calm()
start("Crime scene is off", {parts = {"city-services", "firefights", "news", "hospital"}})
close = ask()
close("shooting", {x = 1, y = 0, z = 5}, 1, 0)
go(20)
expect(#kept.crime_scene_ask == 1 and #kept.crime_scene == 0 and #kept.road_closed == 0, "nothing is closed and nobody waits")
calm()

-- ---------------------------------------------------------------- a bad accident: City services works, the road is closed until it is clear
start("a crash with two hurt and one trapped")
local hurt = {G.add("ped", {x = 1, y = 1, z = 5}), G.add("ped", {x = -1, y = 2, z = 5})}
for _, p in ipairs(hurt) do G.hp[p] = 40 end
W.emit("incident_open", {id = "crash1", from = "city-traffic", kind = "crash", at = {x = 0, y = 0, z = 5}, hurt = 2, trapped = 1, fire = false, danger = false, text = "Two cars", who = {tostring(hurt[1]), tostring(hurt[2])}})
expect(go(150, function() return had("crime_scene", "state", "closed") end), "the officers who are there close the road", last("crime_scene").state)
expect(last("crime_scene").kind == "accident" and last("crime_scene").id == "crash1", "it is the accident, under its own id", tostring(last("crime_scene").kind) .. " " .. tostring(last("crime_scene").id))
expect(had("service_ask", "kind", "forensics") == nil, "nobody looks for traces")
expect(go(600, function() return had("crime_scene", "state", "over") end), "once the hurt are away the road opens", last("crime_scene").state)
go(5)
expect(last("road_closed").on == false, "the road is open", last("road_closed").on)
calm()

-- ---------------------------------------------------------------- the player goes away and comes back
start("away and back")
ask()("shooting", {x = 1, y = 0, z = 5}, 1, 1)
go(60, function() return had("crime_scene", "state", "closed") end)
W.at = {x = 14, y = -900, z = 5}
go(20)
expect(last("road_closed").on == false, "far away the road is given back", last("road_closed").on)
local things = 0 for e, k in pairs(G.kind) do if k == "thing" and G.at[e] then things = things + 1 end end
expect(things == 0, "nothing stays behind", things)
W.at = {x = 14, y = -8, z = 5}
expect(go(60, function() return last("crime_scene").state == "closed" end), "back again it stands there still", last("crime_scene").state)
calm()

-- ---------------------------------------------------------------- at night
start("at night")
W.minute = W.minute // 1440 * 1440 + 23 * 60
ask()("murder", {x = 1, y = 0, z = 5}, 1, 0)
go(60, function() return had("crime_scene", "state", "closed") end)
go(3)
expect(G.lights and #G.lights >= 1 and #G.lights <= 16, "floodlights are on", G.lights and #G.lights)
calm()

-- ---------------------------------------------------------------- nobody found out who it was: a case for the player
start("a cold case", {parts = {"city-services", "crime-scene", "firefights", "news", "cases"}, seed = 5})
ask()("murder", {x = 1, y = 0, z = 5}, 1, 0)
go(400, function() return had("crime_scene", "state", "over") end)
local id = last("crime_scene").id
W.days(6)
expect(had("crime_scene_result", "state", "cold"), "nobody was caught", last("crime_scene_result").state)
W.minute = W.minute // 1440 * 1440 + 12 * 60 go(600)      -- calls keep to the day, and to the gap after what happened last
local text = table.concat(W.logs, "\n")
expect(text:find("cases: street: murder in Ocean Beach stays open, 4 traces, yours", 1, true) ~= nil, "Cases keeps it with its traces, and knows that you were part of it")
expect(text:find("gets in touch about the scene in Ocean Beach", 1, true) ~= nil, "days later somebody calls about it")
calm()

-- the same, but the police know who it was: nobody calls
start("known who it was", {parts = {"city-services", "crime-scene", "firefights", "news", "cases"}, seed = 5})
ask()("murder", {x = 1, y = 0, z = 5}, 1, 0)
go(400, function() return had("crime_scene", "state", "over") end)
W.emit("crime_scene_result", {id = last("crime_scene").id, from = "police-duty", kind = "murder", state = "known", text = "An officer on duty had fired.", area = "Ocean Beach", day = W.minute // 1440})
W.days(6)
expect(#kept.crime_scene_result == 1, "Crime scene says nothing more about it", #kept.crime_scene_result)
expect(table.concat(W.logs, "\n"):find("gets in touch about the scene", 1, true) == nil, "and nobody asks you to find out")
calm()

print(string.format("%s: %d checks, %d failed", failed == 0 and "closed_off_test: PASS" or "closed_off_test: FAIL", checks, failed))
os.exit(failed == 0 and 0 or 1)
