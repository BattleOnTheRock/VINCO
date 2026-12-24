-- City jobs: firefighter, paramedic, bus driver and breakdown service, one call after the other. Calls come up on real roads 250 to
-- 700 m away (vh.road_near). Pay goes through the game's own pay-in (vh.cash_add), more with the right vehicle.
--   fire       FIRE::START_SCRIPT_FIRE as the menu's fire gun starts it; out when GET_NUMBER_OF_FIRES_IN_RANGE says none
--   patient    TASK_KNOCKED_OUT, the menu's own way of putting someone on the ground; three questions at their side, and the ride to one
--              of the twelve hospitals (hospitals.txt) for those who need it. Their condition is a number of this mod
--   passengers walk on and off by the game's enter and leave tasks; the lines with names are streets with many stops (lines.txt)
--   breakdown  a car that does not start, one of three causes; a tow truck comes from City services when that is on
--   ranks      job.lua: 2 night rate, 3 big call-outs, 4 you are asked before each call, 5 the control room
-- Everything spawned is taken away again. The flow follows the Taxi mod. Ideas: the service jobs of GTA III to V; no code
-- taken. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS > Library. In testing.
-- Not seen in the game yet: the patient getting into the ambulance, the siren switched on by us, kneeling beside the patient.

local ID = "city-jobs"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local JOBS = {"Firefighter", "Paramedic", "Bus driver", "Breakdown service"}
local TITLES = {"Fire call", "Ambulance call", "Bus line", "Breakdown call", "Big call-out"}
local RIGHT = {{"firetruk"}, {"ambulance"}, {"bus2", "airbus", "rentalbus"}, {"towtruck"}, {"firetruk", "ambulance"}}
local PEOPLE = {"a_f_y_aa_nightlife_casual_mixed_mid_00", "a_m_y_aa_tourist_casual_mixed_mid_00",
                "a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_localnightlife_casual_mixed_mid_00"}
local KNOCKED = 0x3F800000                       -- the bits of 1.0: the native table calls this cell an int, the menu passes 1.0
local cfg                                        -- the page's settings
local old = vh.store.get("cfg", {job = 1})
local stats = vh.store.get("stats", {done = 0, earned = 0})
stats.jobs = type(stats.jobs) == "table" and stats.jobs or {0, 0, 0}
local working, call, nextCall, nextTick = false, nil, 0, 0
local jobNow                                     -- the job taken from the part Work; else the one of the settings
local sheet                                      -- this shift: {from, to = minutes of the game, calls, good, pay, late}
local community = vh.store.get("community", {left = 0})      -- calls a court has given you, without pay
local control                                    -- the control room's call: {kind, id, at, since, state}

local J = load(vh.read_file("job.lua"), "=job")()(vh, S, ID, {
  label = "City jobs", names = {"Trainee", "On the rota", "Crew leader", "Station officer", "Dispatcher"}, steps = {0, 6, 15, 30, 50},
  opens = {"", "Calls at night pay half as much again.", "Big call-outs come in now and then.", "You are asked before each call.", "You can work in the control room."},
  count = function() return stats.done end})
local HOSPITALS = J.places("hospitals.txt").hospital or {}
local LINES = {}                                 -- {no, name, stops = {{x, y, z, name}, ...}}
for line in (vh.read_file("lines.txt") or ""):gmatch("[^\r\n]+") do
  local no, name, x, y, z, stop = line:match("^(%d+)|([^|]+)|([^|]+)|([^|]+)|([^|]+)|(.+)$")
  if no then
    no = tonumber(no)
    LINES[no] = LINES[no] or {no = no, name = name, stops = {}}
    table.insert(LINES[no].stops, {x = tonumber(x), y = tonumber(y), z = tonumber(z) or 0.0, name = stop})
  end
end

local function n(name, ...) return vh.native(name, ...) end
local function try(name, ...) return pcall(n, name, ...) end      -- something nice to have: this build may lack it
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
local function alive(e) return e and n("ENTITY::DOES_ENTITY_EXIST", e) and not n("ENTITY::IS_ENTITY_DEAD", e) end
local function using(p) return n("PED::GET_VEHICLE_PED_IS_USING", p, false) end
local function myCar() local p = me(); return p and using(p) end
local function seconds(s) return vh.ticks() + s * 1000 end
local function job() return jobNow or cfg.job end

local lastCar                                    -- the vehicle you came with: it counts when you stand beside it
local function rightVehicle()
  if not lastCar or not n("ENTITY::DOES_ENTITY_EXIST", lastCar) then return false end
  local name = string.lower((vh.model_name(vh.model_key(lastCar))) or "")
  for _, part in ipairs(RIGHT[call and call.kind or job()]) do if name:find(part, 1, true) then return true end end
  return false
end
local chosen                                     -- the spot you said yes to: {at, h, d}
local function roadSpot(near, far)
  if chosen then local c = chosen; chosen = nil; return c[1], c[2], c[3] end
  local p = pos(me())
  near, far = near * cfg.far / 100, far * cfg.far / 100
  for _ = 1, 12 do
    local a, d = math.random() * 2 * math.pi, near + math.random() * (far - near)
    local at, h = vh.road_near({x = p.x + math.cos(a) * d, y = p.y + math.sin(a) * d, z = p.z})
    if at then
      local dd = flat(at, p)
      if dd > near * 0.7 and dd < far * 1.4 and math.abs(at.z - p.z) < 40 then return at, h, dd end
    end
  end
end
local function beside(at, h, side, along)        -- off the lane, at the kerb; along: so many metres further down the road
  local r = math.rad(h or 0)
  along = along or 0
  return {x = at.x + math.cos(r) * side - math.sin(r) * along, y = at.y + math.sin(r) * side + math.cos(r) * along, z = at.z + 0.6}
end
local function person(at)
  local key = vh.find_model(PEOPLE[math.random(#PEOPLE)])
  local p = key and vh.spawn_ped(key, at, math.random() * 2 * math.pi)
  if not p then return nil end
  n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", p, true)
  n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", p, true, true)
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
  return p
end
local function wander(p)
  if not alive(p) then return end
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
  n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0)
  vh.release(p)   -- gone once you are away, also when the mod is switched off
end

-- The siren (in testing): the names are those City services uses for its crews; a driver who is the player may switch it off again.
local function siren(on)
  if not call or call.siren == on or not lastCar or not n("ENTITY::DOES_ENTITY_EXIST", lastCar) then return end
  if on and not rightVehicle() then return end
  call.siren = on
  try("VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON", lastCar, on)
  try("VEHICLE::_0xBF8DB1700AE93DC1", lastCar, on)
  try("VEHICLE::_0x1B9107B9A2DDFF65", lastCar, on)
  if on then vh.after(3000, function() if call and call.siren and lastCar then vh.log("city-jobs: siren on, the game says " .. tostring(n("VEHICLE::IS_VEHICLE_SIREN_ON", lastCar))) end end) end
end
local function kneel(on)                         -- you, beside the patient (in testing)
  if not cfg.kneel or not call or call.kneel == on then return end
  call.kneel = on
  local p = me()
  if on then S.pose(p, "inspect", function(name, ok) vh.log("city-jobs: you kneel: " .. tostring(name) .. " " .. (ok and "runs" or "did not start")) end) else S.still(p) end
end

local function clear()
  if not call then return end
  if call.siren then siren(false) end
  if call.kneel then kneel(false) end
  if call.ask then vh.note_close(call.ask) end
  if call.service then vh.emit("service_done", {id = call.service}) end
  if call.mark then vh.marker_remove(call.mark) end
  if call.fire then n("FIRE::STOP_FIRE_IN_RANGE", call.at, 12.0) end
  if call.wreck then vh.delete(call.wreck) end
  if call.car2 then vh.release(call.car2) end
  for _, p in ipairs(call.people or {}) do
    if alive(p) and using(p) and not call.drives then n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0) end
    if call.drives then vh.release(p) else wander(p) end
  end
  call = nil
end
local function tellRoom() vh.emit("stage_people", {from = ID .. ".call", n = call and #(call.people or {}) or 0}) end
local function onSheet(good, sum, late)
  if not sheet then return end
  sheet.calls, sheet.good, sheet.pay, sheet.late = sheet.calls + 1, sheet.good + (good and 1 or 0), sheet.pay + (sum or 0), sheet.late + (late and 1 or 0)
end
-- What a call brings: night rate, community service, the sheet of the shift, the part Work. -> ok, why, sum
local function reward(kind, pay, stars, since)
  local title, before = TITLES[kind] or "Control room", J.rank()
  local ok, why, sum = true, nil, 0
  if community.left > 0 then
    community.left = community.left - 1
    vh.store.set("community", community)
    if community.left == 0 then vh.emit("community_done", {id = community.id}) end
  else ok, why, sum = J.book(title, pay) end
  if ok then
    stats.done, stats.earned = stats.done + 1, stats.earned + sum
    stats.jobs[kind] = (stats.jobs[kind] or 0) + 1
    vh.emit("city_job_done", {})
    vh.store.set("stats", stats)
    J.grown(before)
  end
  onSheet(true, ok and sum, stars and stars < 3)
  J.over{id = tostring(kind), title = title, pay = ok and sum or 0, good = true, stars = stars or 5, since = since}
  return ok, why, sum
end
local function finish(text, pay, stars)
  local bonus, kind, since = pay and rightVehicle(), call and call.kind or 1, call and call.since0
  clear()
  tellRoom()
  nextCall = seconds(math.floor(cfg.pause * (0.6 + math.random() * 0.8)))
  if not pay then
    onSheet(false)
    J.over{id = tostring(kind), title = TITLES[kind], good = false, stars = 1, since = since}
    return vh.notify(text)
  end
  local night, unpaid = J.rank() >= 2 and J.night(), community.left > 0
  local sum = math.max(1, math.min(5000, math.floor(math.min(2000, pay * (bonus and 1.5 or 1)) * (night and 1.5 or 1) * cfg.pay / 100)))
  local ok, why, got = reward(kind, sum, stars, since)
  if unpaid then return vh.notify(text .. " - " .. (community.left > 0 and "community service, " .. community.left .. " more calls" or "your community service is done")) end
  vh.notify(ok and string.format("%s - $%d%s%s", text, got, bonus and " (with the right vehicle)" or "", night and " (night rate)" or "") or (text .. " - not paid: " .. tostring(why)))
end
local function noSpawn() working = false; call = nil; vh.notify("City jobs: nothing could be placed - is SETTINGS > Labs > experimental spawning ON?") end
local function mark(at, name, colour)
  if call.mark then vh.marker_remove(call.mark) end
  call.mark = vh.marker_add(at, "objective")
  if call.mark then vh.marker_name(call.mark, name); vh.marker_colour(call.mark, colour) end
end

local function burningCar(spot, h)
  local key = vh.find_model("sultan")
  local wreck = key and vh.spawn_vehicle(key, spot, math.rad(h or 0))
  if not wreck then return nil end
  n("VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_DAMAGE", wreck, true)      -- it burns, it must not blow up
  n("VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_FIRES", wreck, true)
  return wreck
end
local START = {}
START[1] = function()
  local at, h, d = roadSpot(250, 600)
  if not at then return end
  local spot = beside(at, h, 3.5)
  local wreck = burningCar(spot, h)
  if not wreck then return noSpawn() end
  call = {kind = 1, at = spot, wreck = wreck, till = seconds((90 + d / 8) * cfg.time / 100), held = 0, people = {}, pay = 250 + d / 3}
  mark(spot, "Fire", "red")
  vh.notify(string.format("Fire service: a car is burning %d m away", math.floor(d)))
end
-- On the ground (2026-12-22): asked of a person far away, whose body the game had put to sleep, the task ended the game.
-- So only near you, on foot, not lying there already, and never while the game is paused.
local function layDown(who, here)
  if (vh.has("paused") and vh.paused()) or not alive(who) or flat(pos(who), here) > 45 then return false end
  if not n("PED::IS_PED_ON_FOOT", who) or n("PED::IS_PED_RAGDOLL", who) then return false end
  n("TASK::TASK_KNOCKED_OUT", who, KNOCKED, false)
  return true
end
local hurt                                       -- somebody another mod told us of: {ped = text, at, since}
local function hurtNearby(p)
  if not hurt or vh.ticks() - hurt.since > 60000 or flat(p, hurt.at) > 900 then hurt = nil; return nil end
  for _, q in ipairs(vh.nearby_people(250, 48)) do
    if tostring(q) == hurt.ped and alive(q) and not (vh.has("story_person") and vh.story_person(q)) then hurt = nil; return q end
  end
end
START[2] = function()
  local p = pos(me())
  local there = hurtNearby(p)
  local at, h, d
  if there then at = pos(there); d = flat(at, p) else at, h, d = roadSpot(200, 600) end
  if not at then return end
  local spot = there and at or beside(at, h, 5.0)
  local who = there or person(spot)
  if not who then return noSpawn() end
  n("TASK::TASK_STAND_STILL", who, -1)            -- they collapse as you come near (layDown)
  call = {kind = 2, at = spot, till = seconds((60 + d / 9) * cfg.time / 100), held = 0, people = {who}, pay = 250 + d / 3, state = "help", condition = 60 + math.random(0, 35), need = 20}
  mark(spot, "Patient", "green")
  vh.notify(string.format("Ambulance: someone collapsed %d m away - be there in %d s", math.floor(d), math.floor((60 + d / 9) * cfg.time / 100)))
end

-- A line with a name: the one with the nearest stop, from there towards its longer end, and back again when it is too short.
local function lineFor(p)
  local best
  for _, l in pairs(LINES) do
    for i, s in ipairs(l.stops) do
      local d = flat(p, s)
      if d < 2500 and (not best or d < best.d) then best = {line = l, i = i, d = d} end
    end
  end
  if not best then return nil end
  local stops, i, step = best.line.stops, best.i, best.i <= #best.line.stops / 2 and 1 or -1
  local route = {}
  while #route < cfg.stops do
    route[#route + 1] = stops[i]
    if not stops[i + step] then step = -step end
    i = i + step
  end
  return best.line, route
end
local function nextStop()
  local at, h, d
  local stop = call.route and call.route[call.stop]
  if stop then
    at, h = vh.road_near({x = stop.x, y = stop.y, z = stop.z})
    if not at or flat(at, stop) > 60 then at, h = {x = stop.x, y = stop.y, z = stop.z}, 0 end
    d = flat(at, pos(me()))
  else at, h, d = roadSpot(250, 500) end
  if not at then return false end
  call.at, call.d = at, d
  call.waiting = {}
  if call.stop < call.stops then
    for i = 1, math.random(1, 3) do
      local s = beside(at, h, 4.5)
      s.x = s.x + (i - 1) * 0.9
      local p = person(s)
      if not p then break end
      n("TASK::TASK_STAND_STILL", p, -1)
      call.waiting[#call.waiting + 1] = p
      call.people[#call.people + 1] = p
    end
  end
  call.till = seconds((90 + d / 5) * cfg.time / 100)
  call.plan, call.early = stop and seconds((25 + d / 9) * cfg.time / 100), nil
  if call.plan then call.till = call.plan + 180000 end
  mark(at, stop and stop.name or "Bus stop", "yellow")
  return true
end
START[3] = function()
  local may, why = J.may("car")
  if not may then nextCall = seconds(30); return vh.notify("Bus: " .. why) end
  local car = myCar()
  if not car or n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", car) < 3 then
    nextCall = seconds(15)
    return vh.notify("Bus: get into a bus, or any vehicle with at least three free seats")
  end
  call = {kind = 3, stop = 1, stops = cfg.stops, people = {}, riders = {}, pay = 0, state = "drive", punctual = 0}
  if cfg.lines then call.line, call.route = lineFor(pos(me())) end
  if not nextStop() then call = nil; return end
  if call.line then return vh.notify(string.format("Bus: line %d, %s - %d stops, be there on time and do not leave early", call.line.no, call.line.name, call.stops)) end
  vh.notify("Bus: " .. cfg.stops .. " stops - the first one is on your map")
end

local CAUSES = {
  {see = "The engine only clicks, and the lights are dim.", fix = "battery"},
  {see = "The car hangs to one side.", fix = "wheel"},
  {see = "Steam comes out from under the bonnet.", fix = "water"},
}
START[4] = function()
  local at, h, d = roadSpot(250, 600)
  if not at then return end
  local spot = beside(at, h, 3.0)
  local key = vh.find_model("sultan")
  local car = key and vh.spawn_vehicle(key, spot, math.rad(h or 0))
  if not car then return noSpawn() end
  local who = person(beside(at, h, 5.0, 2))
  call = {kind = 4, at = spot, wreck = car, till = seconds((150 + d / 8) * cfg.time / 100), held = 0, people = {who}, pay = 300 + d / 3, cause = math.random(#CAUSES), tries = 0, state = "drive"}
  if who then n("TASK::TASK_STAND_STILL", who, -1) end
  n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, false, true, true)
  if call.cause == 2 then n("VEHICLE::SET_VEHICLE_TYRE_BURST", car, 0, true, 1000.0) end
  if call.cause == 3 then n("VEHICLE::SET_VEHICLE_DOOR_OPEN", car, 4, false, false) end
  mark(spot, "Breakdown", "yellow")
  vh.notify(string.format("Breakdown service: a car does not start, %d m away", math.floor(d)))
end
-- Two injured and a fire: both get worse, the one beside the fire faster while it burns.
START[5] = function()
  local at, h, d = roadSpot(300, 600)
  if not at then return end
  local spot = beside(at, h, 3.5)
  local wreck = burningCar(spot, h)
  if not wreck then return noSpawn() end
  local a, b = person(beside(at, h, 5.0, 6)), person(beside(at, h, 5.0, 18))
  if not a or not b then vh.delete(wreck); for _, p in ipairs({a, b}) do vh.release(p) end return noSpawn() end
  for _, p in ipairs({a, b}) do n("TASK::TASK_STAND_STILL", p, -1) end
  call = {kind = 5, at = spot, wreck = wreck, till = seconds((90 + d / 8) * cfg.time / 100), held = 0, people = {a, b}, pay = 500 + d / 3,
          hurt = {{ped = a, condition = 80, sinks = 1.0, held = 0}, {ped = b, condition = 55, sinks = 0.35, held = 0}}}
  mark(spot, "Big call-out", "red")
  vh.notify(string.format("Big call-out: a burning car and two injured, %d m away - who comes first is up to you", math.floor(d)))
end

-- ------------------------------------------------------------------ the patient
local FINDINGS = {
  {cases = {{"Blood: a deep cut on the arm, it bleeds heavily.", "press"}, {"Blood: only a few scratches.", "on"}},
   options = {{id = "press", text = "Press on the wound"}, {id = "on", text = "Nothing to do here, go on"}, {id = "water", text = "Give them water"}}},
  {cases = {{"Breathing: no breath to feel.", "massage"}, {"Breathing: fast and shallow.", "sit"}, {"Breathing: calm and even.", "on"}},
   options = {{id = "massage", text = "Heart massage"}, {id = "sit", text = "Raise the upper body"}, {id = "on", text = "Nothing to do here, go on"}}},
  {cases = {{"Consciousness: no answer, the eyes stay closed.", "side"}, {"Consciousness: they answer, but slowly.", "talk"}},
   options = {{id = "side", text = "Recovery position"}, {id = "talk", text = "Keep talking to them"}, {id = "up", text = "Help them stand up"}}},
}
-- Three quick questions. All right: half the time. Each wrong one: 15 off their condition. No answer: neither.
local function examine(i)
  local c = call
  if i == 1 then c.finds = {math.random(2), math.random(3), 0}; c.finds[3] = c.finds[2] == 1 and 1 or math.random(2); c.right = 0 end
  local f = FINDINGS[i]
  if not f then
    c.ask = nil
    if c.right == 3 then c.need = 10; vh.notify("Ambulance: well done, they get better quickly")
    elseif c.wrong then vh.notify("Ambulance: that was not right, their condition is at " .. math.floor(c.condition) .. " %") end
    return
  end
  local case = f.cases[c.finds[i]]
  c.ask = vh.talk{ped = c.people[1], name = "Patient", text = case[1], side = math.floor(c.condition) .. " %", options = f.options, seconds = 15, on_answer = function(id)
    if call ~= c then return end
    if id == case[2] then c.right = c.right + 1
    elseif id then c.wrong = true; c.condition = math.max(5, c.condition - 15) end
    examine(i + 1)
  end}
end
local function backOnFeet(now)
  local left = math.max(0, call.till - now) / 1000
  return finish("Ambulance: the patient is back on their feet", call.pay + left * 2, math.max(3, math.ceil(call.condition / 20)))
end
local function treated(now, p, here)
  local who = call.people[1]
  n("TASK::CLEAR_PED_TASKS", who, true, false)
  n("PED::REVIVE_INJURED_PED", who)
  kneel(false)
  if not cfg.hospital or call.condition >= 75 then return backOnFeet(now) end
  local car = lastCar and n("ENTITY::DOES_ENTITY_EXIST", lastCar) and flat(pos(lastCar), here) < 40 and lastCar
  local goal = J.near(HOSPITALS, here, 0, 5000)[1]
  local seat
  if car and goal then for i = 2, 0, -1 do if i < n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", car) and n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, i) then seat = i break end end end
  if seat then
    call.state, call.car, call.seat, call.since, call.goal, call.way = "load", car, seat, now, goal[1], goal[2]
    n("TASK::TASK_ENTER_VEHICLE", who, car, 12000, seat, 1.0, 1)
    return vh.notify("Ambulance: they need a hospital - they get in with you")
  end
  call.state, call.since = "handed", now         -- no seat for them: the part Hospital may send its own
  call.ride = ID .. ":" .. now
  vh.emit("hospital_ask", {id = call.ride, from = ID, who = "person", ped = tostring(who), hurt = math.floor(100 - call.condition), at = {x = call.at.x, y = call.at.y, z = call.at.z}})
end
local function ride(now, p, here)                -- calm driving helps, a crash and a hard stop do not
  local who, car = call.people[1], call.car
  if not using(who) then return backOnFeet(now) end
  local v = n("ENTITY::GET_ENTITY_SPEED", car)
  local health = n("VEHICLE::GET_VEHICLE_BODY_HEALTH", car) or 1.0
  if health <= 1.5 then health = health * 1000 end
  local jolt = math.abs(v - (call.v or v))
  local hard = jolt > 3 or v > 32
  call.condition = call.condition - (hard and 0.12 or 0.03) - (jolt > 6 and 3 or 0) - math.max(0, (call.health or health) - health) / 10
  call.v, call.health = v, health
  if call.condition <= 0 then return finish("Ambulance: the patient did not make it") end
  if flat(here, call.at) < 30 and v < 0.7 then
    local c = math.floor(call.condition)
    return finish(string.format("Ambulance: handed over at %s, condition %d %%", call.goal.name, c), call.pay + call.way / 8 + c * 3, math.max(1, math.ceil(c / 20)))
  end
end

local STEP = {}
STEP[1] = function(now, p, here)
  local d = flat(here, call.at)
  vh.emit("fire_job", {on = true})               -- this fire is yours: the fire service of Better Life stays away
  if not call.fire then
    if d < 130 then                              -- lit when you come near: a fire far away is not kept by the game
      n("FIRE::START_SCRIPT_FIRE", {x = call.at.x, y = call.at.y, z = call.at.z}, 25.0, 0, 1.0, 0)
      call.fire, call.litAt = true, now
    elseif now > call.till then return finish("Fire service: too late, it burnt out") end
    return
  end
  local burning = n("FIRE::GET_NUMBER_OF_FIRES_IN_RANGE", call.at, 9.0)
  if now - call.litAt < 5000 then return end
  if burning == 0 then
    if now - call.litAt < 9000 and not call.again then call.again, call.fire = true, false; return end   -- it never caught: once more
    return finish("Fire service: the fire is out", d < 60 and call.pay or nil)
  end
  if d < 7 and n("PED::IS_PED_ON_FOOT", p) then
    call.held = call.held + 1
    if call.held == 1 then vh.notify("Fire service: stay close, you are putting it out") end
    if call.held >= 24 then n("FIRE::STOP_FIRE_IN_RANGE", call.at, 12.0); return finish("Fire service: the fire is out", call.pay) end
  end
  if now - call.litAt > 180000 then finish("Fire service: another crew had to do it") end
end
STEP[2] = function(now, p, here)
  local who = call.people[1]
  if not alive(who) then return finish("Ambulance: the patient did not make it") end
  if call.state == "load" then
    if using(who) then
      call.state = "ride"
      call.at = J.kerb(call.goal, 0)
      call.till = now + 600000
      mark(call.at, call.goal.name, "green")
      return vh.notify(string.format("Ambulance: to %s, %s - drive calmly, condition %d %%", call.goal.name, J.dist(call.way), math.floor(call.condition)))
    end
    if now - call.since > 13000 then n("PED::SET_PED_INTO_VEHICLE", who, call.car, call.seat); call.since = now end      -- a door in the way: straight in
    return
  elseif call.state == "ride" then return ride(now, p, here)
  elseif call.state == "handed" then
    if call.taken and (call.taken == "over" or now - call.since > 90000) then
      return finish("Ambulance: another crew takes them to the hospital", call.pay, 4)
    elseif not call.taken and now - call.since > 1500 then return backOnFeet(now) end
    return
  end
  if call.ask then call.till = call.till + 250; return end      -- the clock waits while you look at them
  if now > call.till then return finish("Ambulance: too late - another ambulance took them") end
  if (call.nextDown or 0) < now then call.nextDown = now + (layDown(who, here) and 6000 or 1000) end   -- lies down as you come near
  if flat(here, pos(who)) < 2.6 and n("PED::IS_PED_ON_FOOT", p) then
    call.held = call.held + 1
    if call.held == 1 then
      vh.notify("Ambulance: stay with them")
      kneel(true)
      if cfg.findings and not call.asked then call.asked = true; examine(1) end
    end
    if call.held >= call.need then return treated(now, p, here) end
  elseif call.held > 0 then call.held = math.max(0, call.held - 2); if call.held == 0 then kneel(false) end end
end
STEP[3] = function(now, p, here)
  local car = myCar()
  if now > call.till then return finish("Bus: too late - the line was cancelled", call.pay > 0 and call.pay or nil, 1) end
  if call.state == "drive" then
    if not car or flat(here, call.at) > 16 or n("ENTITY::GET_ENTITY_SPEED", car) > 0.7 then return end
    call.state, call.since, call.car = "stop", now, car
    call.pay = call.pay + 25 + #call.riders * (10 + call.d / 40)
    if call.plan then call.late = now > call.plan + 20000 end
    local off = call.stop == call.stops and #call.riders or math.random(0, #call.riders)
    for _ = 1, off do
      local r = table.remove(call.riders, 1)
      if alive(r) then n("TASK::TASK_LEAVE_ANY_VEHICLE", r, 0, 0) end
    end
    local seat = 0
    local seats = n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", car)
    for _, w in ipairs(call.waiting) do
      while seat < seats and not n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, seat) do seat = seat + 1 end
      if seat >= seats then wander(w) else n("TASK::TASK_ENTER_VEHICLE", w, car, 12000, seat, 1.5, 1); call.riders[#call.riders + 1] = w; seat = seat + 1 end
    end
    vh.notify(string.format("Bus: stop %d of %d - wait for the doors", call.stop, call.stops))
  else
    if not car then return end
    local ready = now - call.since > 13000
    if not ready and now - call.since > 3000 then
      ready = true
      for _, r in ipairs(call.riders) do if alive(r) and not using(r) then ready = false end end
    end
    if not ready then return end
    if call.plan and call.stop < call.stops then      -- the timetable: on the road again no earlier than planned
      if now < call.plan and flat(here, call.at) < 25 then
        if not call.told or call.told ~= call.stop then call.told = call.stop; vh.notify("Bus: you are early - leave when the clock is at zero") end
        return
      end
      call.early = now < call.plan
      if call.early then vh.notify("Bus: too early - somebody still ran for the bus") end
    end
    if call.plan and not call.late and not call.early then call.punctual = call.punctual + 1 end
    for i = #call.riders, 1, -1 do              -- who did not make it stays behind
      if not alive(call.riders[i]) or not using(call.riders[i]) then wander(call.riders[i]); table.remove(call.riders, i) end
    end
    local function endOfLine()
      if not call.line then return finish("Bus: end of the line", call.pay) end
      local share = call.punctual / call.stops
      return finish(string.format("Bus: end of the line, %d of %d stops on time", call.punctual, call.stops), call.pay * (1 + 0.4 * share), math.max(1, math.floor(1.5 + 4 * share)))
    end
    if call.stop >= call.stops then return endOfLine() end
    call.stop = call.stop + 1
    call.state = "drive"
    if not nextStop() then return endOfLine() end
    vh.notify(string.format("Bus: %d on board, next stop on your map", #call.riders))
  end
end

local function chooseWork(c, id)
  if call ~= c then return end
  c.ask, c.askedAt = nil, vh.ticks()
  if id == "tow" then
    c.state, c.since, c.service = "tow", vh.ticks(), ID .. ":" .. vh.ticks()
    return vh.emit("service_ask", {id = c.service, from = ID, kind = "tow", at = {x = c.at.x, y = c.at.y, z = c.at.z}, text = "Broken-down car"})
  end
  if id then c.state, c.held, c.work = "fix", 0, id end
end
local function lookAtCar()
  local c = call
  local spent = c.tries >= 2 and "You have tried enough" or nil
  c.askedAt = vh.ticks()
  c.ask = vh.talk{ped = c.people[1], name = "Driver", text = CAUSES[c.cause].see, seconds = 20, options = {
    {id = "battery", text = "Charge the battery", why = spent}, {id = "wheel", text = "Change a wheel", why = spent},
    {id = "water", text = "Fill up the coolant", why = spent}, {id = "tow", text = "Have it towed", right = "60 %"}},
    on_answer = function(id) chooseWork(c, id) end}
end
STEP[4] = function(now, p, here)
  local car, who = call.wreck, call.people[1]
  if not n("ENTITY::DOES_ENTITY_EXIST", car) or n("ENTITY::IS_ENTITY_DEAD", car) then return finish("Breakdown service: the car is beyond repair") end
  local d = flat(here, call.at)
  if call.state == "drive" then
    if now > call.till then return finish("Breakdown service: too late - somebody else helped") end
    if not call.ask and d < 5 and n("PED::IS_PED_ON_FOOT", p) and now - (call.askedAt or -1e9) > 4000 then lookAtCar() end
  elseif call.state == "fix" then
    if d > 6 or not n("PED::IS_PED_ON_FOOT", p) then return end
    call.held = call.held + 1
    if call.held == 1 then vh.notify("Breakdown service: stay at the car, you are working on it") end
    if call.held < 24 then return end
    if call.work ~= CAUSES[call.cause].fix then
      call.tries, call.state, call.askedAt = call.tries + 1, "drive", nil
      call.pay = call.pay * 0.7
      return vh.notify("Breakdown service: that was not it - have another look")
    end
    n("VEHICLE::SET_VEHICLE_FIXED", car)
    n("VEHICLE::SET_VEHICLE_DOORS_SHUT", car, false)
    n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, true, true, false)
    if alive(who) then n("TASK::TASK_ENTER_VEHICLE", who, car, 12000, -1, 1.0, 1) end
    call.state, call.since = "leave", now
    vh.notify("Breakdown service: it runs again")
  elseif call.state == "leave" then
    if alive(who) and using(who) then
      n("TASK::TASK_VEHICLE_DRIVE_WANDER", who, car, 14.0, 786603, false)
      call.drives = true
    elseif now - call.since < 14000 then return end
    call.car2, call.wreck = car, nil               -- it stays theirs: the game takes it once it is out of sight
    finish("Breakdown service: the car is on the road again", call.pay, 5 - call.tries)
  elseif call.state == "tow" then
    if call.truck == "working" then
      if now - call.since > 6000 then return finish("Breakdown service: the tow truck takes it", call.pay * 0.6, 3) end
    elseif call.truck == "none" or call.truck == "gone" or not call.truck and now - call.since > 1500 or now - call.since > 150000 then
      finish("Breakdown service: a tow truck fetches it later", call.pay * 0.6, 3)
    end
  end
end
STEP[5] = function(now, p, here)
  local d = flat(here, call.at)
  vh.emit("fire_job", {on = true})
  if not call.fire and not call.out then
    if d < 130 then
      n("FIRE::START_SCRIPT_FIRE", {x = call.at.x, y = call.at.y, z = call.at.z}, 25.0, 0, 1.0, 0)
      call.fire, call.litAt = true, now
    elseif now > call.till then finish("Big call-out: too late, others were there first") end
    return
  end
  local foot = n("PED::IS_PED_ON_FOOT", p)
  if not call.out and now - call.litAt > 5000 then
    if n("FIRE::GET_NUMBER_OF_FIRES_IN_RANGE", call.at, 9.0) == 0 then call.out = true
    elseif d < 5 and foot then
      call.held = call.held + 1
      if call.held >= 24 then n("FIRE::STOP_FIRE_IN_RANGE", call.at, 12.0); call.out = true end
    end
    if call.out then call.fire = false; vh.notify("Big call-out: the fire is out") end
  end
  local open, saved, sum = not call.out, 0, 0
  if (call.nextDown or 0) < now then
    call.nextDown = now + 1500
    for _, q in ipairs(call.hurt) do if not q.done then layDown(q.ped, here) end end
  end
  for i, q in ipairs(call.hurt) do
    if not q.done then
      q.condition = q.condition - 0.25 * (i == 1 and call.out and 0.3 or q.sinks)
      if not alive(q.ped) or q.condition <= 0 then
        q.done, q.condition = "lost", 0
        vh.notify("Big call-out: you came too late for one of them")
      elseif foot and flat(here, pos(q.ped)) < 2.6 then
        q.held = q.held + 1
        if q.held >= 12 then
          q.done = "saved"
          n("TASK::CLEAR_PED_TASKS", q.ped, true, false)
          n("PED::REVIVE_INJURED_PED", q.ped)
          vh.notify("Big call-out: one of them is safe, condition " .. math.floor(q.condition) .. " %")
        end
      end
    end
    open = open or not q.done
    if q.done == "saved" then saved, sum = saved + 1, sum + q.condition end
  end
  if not open then
    return finish(string.format("Big call-out: over, %d of 2 saved", saved), call.pay * (0.4 + 0.3 * saved) + sum * 4, 1 + 2 * saved)
  end
  if now - call.litAt > 240000 then finish("Big call-out: other crews had to do it") end
end

-- ------------------------------------------------------------------ the control room (rank 5): City services' crews drive, you keep 40 %
local CONTROL = {
  {kind = "ambulance", ask = "Control room: somebody collapsed %s from you, $%d for you. Send the ambulance?", text = "Somebody collapsed", done = "Control room: the ambulance did its work - $%d"},
  {kind = "patrol", ask = "Control room: a quarrel %s from you, $%d for you. Send a patrol car?", text = "A quarrel", done = "Control room: the patrol car did its work - $%d"},
  {kind = "mechanic", ask = "Control room: a car does not start %s from you, $%d for you. Send the mechanic?", text = "Broken-down car", done = "Control room: the mechanic did the work - $%d"},
}
local function controlCall()
  local at, _, d = roadSpot(60, 170)
  if not at then return end
  local k = CONTROL[math.random(#CONTROL)]
  local pay = math.floor((450 + d) * 0.4 * cfg.pay / 100)
  local c = {kind = k, at = at, pay = pay, state = "ask", id = ID .. ":" .. vh.ticks(), since = vh.ticks()}
  control = c
  local function answer(yes)
    if control ~= c then return end
    c.ask = nil
    if not yes then control = nil; nextCall = seconds(20); return end
    c.state, c.since = "sent", vh.ticks()
    vh.emit("service_ask", {id = c.id, from = ID, kind = k.kind, at = {x = at.x, y = at.y, z = at.z}, text = k.text})
  end
  c.ask = J.ask(string.format(k.ask, J.dist(d), S.wage(pay)), "Control room", "Send them", "Not now", answer)
  if not c.ask then control = nil end
end
local function controlStep(now)
  local c = control
  if c.state ~= "sent" then return end
  local plain = not c.crew and now - c.since > 2000 or c.crew == "none"      -- nobody of City services: other crews do it, out of sight
  if plain and now - c.since < 45000 then return end
  if not plain and not (c.crew == "working" and now - c.at0 > 8000 or c.crew == "gone") and now - c.since < 180000 then return end
  control = nil
  vh.emit("service_done", {id = c.id})
  nextCall = seconds(cfg.pause)
  local ok, why, sum = reward(6, c.pay, 5, c.since)
  vh.notify(ok and string.format(c.kind.done, sum) or "Control room: not paid - " .. tostring(why))
end
local function dropControl()
  if not control then return end
  if control.ask then vh.note_close(control.ask) end
  if control.state == "sent" then vh.emit("service_done", {id = control.id}) end
  control = nil
end

vh.on("service_state", function(_, v)
  if type(v) ~= "table" then return end
  if call and call.service == v.id then call.truck = v.state; if v.state == "working" then call.since = vh.ticks() end end
  if control and control.id == v.id then control.crew = v.state; if v.state == "working" then control.at0 = vh.ticks() end end
end)
vh.on("hospital_state", function(_, v)
  if type(v) ~= "table" then return end
  if call and call.ride == v.id and v.state ~= "none" then call.taken = (v.state == "driving" or v.state == "arrived" or v.state == "treated" or v.state == "over") and "over" or "coming" end
  if hurt and hurt.id == v.id and v.state ~= "none" then hurt = nil end      -- the part Hospital looks after them
end)
vh.on("hospital_ask", function(_, v)             -- somebody hurt whom another mod reports: the next call of a paramedic
  if type(v) == "table" and v.who == "person" and v.from ~= ID and type(v.at) == "table" and tonumber(v.at.x) and tonumber(v.at.y) then
    hurt = {id = v.id, ped = tostring(v.ped), at = {x = v.at.x, y = v.at.y}, since = vh.ticks()}
  end
end)
vh.on("verdict", function(_, v)                  -- a court's community service: calls without pay
  if type(v) ~= "table" or v.result ~= "community" then return end
  community.left, community.id = math.max(2, math.min(8, community.left + (tonumber(v.days) or 3))), v.id
  vh.store.set("community", community)
  vh.notify("City jobs: community service, " .. community.left .. " calls without pay")
end)

local function shiftText(s) return string.format("%d calls, %d done well, %d in a poor time, $%d", s.calls, s.good - s.late, s.late, s.pay) end
local function endShift()
  dropControl()
  if sheet and sheet.calls > 0 then
    sheet.day = S.day()
    vh.store.set("sheet", sheet)
    vh.note{kind = "receipt", title = "Sheet of your shift", text = shiftText(sheet), amount = "$" .. sheet.pay, seconds = 12}
  end
  sheet, jobNow = nil, nil
end

vh.on_frame(function()
  local now = vh.ticks()
  if call and cfg.show then
    if call.kind == 2 and call.state == "ride" then
      vh.task_line("call", {left = call.goal.name, mid = "Condition " .. math.floor(call.condition) .. " %", progress = math.max(0, math.min(1, call.condition / 100)), warn = call.condition < 30})
    elseif call.kind == 5 and call.litAt then
      local a, b = call.hurt[1], call.hurt[2]
      vh.task_line("call", {left = call.out and "The fire is out" or "The car burns", mid = string.format("Injured: %d %%, %d %%", math.floor(a.condition), math.floor(b.condition)), warn = math.min(a.done and 99 or a.condition, b.done and 99 or b.condition) < 30})
    elseif call.kind ~= 1 or not call.fire then
      local left = math.max(0, ((call.plan or call.till) - now) // 1000)
      vh.task_line("call", {left = ({"Fire", "Patient", "Bus stop " .. (call.stop or 1) .. " of " .. (call.stops or 1), "Breakdown", "Big call-out"})[call.kind], mid = string.format("%d:%02d", left // 60, left % 60),
        warn = left < 20 and not (call.plan and call.state == "stop")})
    end
  end
  if not working or now < nextTick then return end
  nextTick = now + 250
  local p = me()
  if not p or n("ENTITY::IS_ENTITY_DEAD", p) then
    if call then clear() end
    endShift()
    working = false
    return
  end
  local car = myCar()
  if car then lastCar = car end
  if call then
    call.since0 = call.since0 or now
    if cfg.siren and car and (call.kind == 1 or call.kind == 2 or call.kind == 5) then siren(flat(pos(p), call.at) > 40) end
    return STEP[call.kind](now, p, pos(p))
  end
  if control then return controlStep(now) end
  if now < nextCall or n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) > 0 then return end
  if vh.has("mission") and vh.mission() then return end
  nextCall = seconds(10)
  if sheet and cfg.hours > 0 and S.minute() >= sheet.from + cfg.hours * 60 then
    endShift()
    working = false
    return vh.notify("City jobs: your shift is over")
  end
  if cfg.control and J.rank() >= 5 then return controlCall() end
  local kind = job()
  if J.rank() >= 3 and kind <= 2 and math.random(100) <= cfg.big and S.room() >= 2 then kind = 5 end
  if cfg.choose and J.rank() >= 4 and kind ~= 3 then
    local at, h, d = roadSpot(250, 600)
    if not at then return end
    nextCall = seconds(25)
    return J.ask(string.format("%s, %s away. Do you take it?", TITLES[kind], J.dist(d)), "Control room", "I take it", "Another one", function(yes)
      if not working or call then return end
      if not yes then nextCall = seconds(4); return end
      nextCall = seconds(10)
      vh.after(0, function() if working and not call then chosen = {at, h, d}; START[kind](); chosen = nil end end)
    end)
  end
  START[kind]()
end)
vh.every(5000, function() if call and call.people and #call.people > 0 then tellRoom() end end)
vh.on("player_spawned", function() if call then clear() end; dropControl() end)
vh.on_stop(function() clear(); dropControl() end)

local function work()
  if working then return vh.notify("City jobs: you are at work") end
  working, nextCall = true, seconds(3)
  sheet = {from = S.minute(), calls = 0, good = 0, pay = 0, late = 0}
  vh.notify(JOBS[job()] .. ": on duty - wait for the first call")
end
local function broken()                          -- a call you leave: it counts for nothing, but the part Work hears of it
  local kind, since = call.kind, call.since0
  clear()
  onSheet(false)
  J.over{id = tostring(kind), title = TITLES[kind], good = false, stars = 0, since = since}
end
local function off() if call then broken() end; working = false; endShift(); vh.notify("City jobs: off duty") end

-- The part Work: the job of the settings first, then the others.
J.offers(function()
  local list, bus, why = {}, J.may("car")
  for i = 0, 2 do
    local k = (cfg.job - 1 + i) % #JOBS + 1
    local no = k == 3 and not bus
    list[#list + 1] = {id = tostring(k), title = JOBS[k], pay = k == 3 and 450 or 400, minutes = k == 3 and 8 or 4, need = k == 3 and "A bus or a car with three free seats" or "Any car, the right one pays more", ok = not no, why = no and why or nil}
  end
  return list
end)
J.take(function(id)
  local k = tonumber(id)
  if not JOBS[k] then return end
  if call then broken() end
  jobNow = k
  if not working then work() else nextCall = seconds(3) end
end)
vh.on("docs_ask", function()
  local s = vh.store.get("sheet")
  if s then vh.emit("docs", {from = ID, list = {{id = "sheet", name = "Sheet of your last shift", group = "Work", sub = "$" .. s.pay, items = {{kind = "text", text = shiftText(s)}, {kind = "text", text = J.rankText()}}}}}) end
end)

local page = vh.page("City jobs")
page:section("Status")
page:status("Now", function()
  if not working then return "Off duty" end
  if control then return control.state == "ask" and "The control room asks" or "A crew is on its way" end
  if not call then return "Waiting for a call" end
  if call.kind == 2 and call.state == "ride" then return "To the hospital" end
  return ({"A fire to put out", "A patient to help", string.format("Stop %d of %d", call.stop or 1, call.stops or 1), "A car that does not start", "A fire and two injured"})[call.kind]
end)
page:status("Distance", function() return call and string.format("%d m", math.floor(flat(pos(me()), call.at))) or "-" end)
page:status("Vehicle", function() return rightVehicle() and "The right one: half as much again" or "Not the job's own" end)
page:help("Fire engine, ambulance or bus: VEHICLE > Spawn > Police & services.")
page:status("Calls done", function() return string.format("%d fires, %d patients, %d bus lines", stats.jobs[1] or 0, stats.jobs[2] or 0, stats.jobs[3] or 0) end)
page:status("And", function() return string.format("%d breakdowns, %d big call-outs, %d from the control room", stats.jobs[4] or 0, stats.jobs[5] or 0, stats.jobs[6] or 0) end)
page:status("Earned", function() return "$" .. stats.earned end)
page:status("Rank", J.rankText)
page:help("2: night rate. 3: big call-outs. 4: you are asked before each call. 5: the control room.")
page:status("This shift", function() return sheet and shiftText(sheet) or "-" end)
page:status("Community service", function() return community.left > 0 and community.left .. " calls without pay" or "none" end)
page:section("Work")
page:action("Start work", work)
page:action("Skip this call", function() if call then broken(); nextCall = seconds(4); vh.notify("City jobs: call handed on") end end)
page:action("End of shift", off)
cfg = page:settings({
  {id = "job", label = "Job", section = "Settings", options = JOBS, default = 1, was = old.job,
   help = "Fire: stand within 7 m for 6 s, or use water. Patient: stand by them for 5 s. Bus: stop within 16 m of the marker."},
  {id = "far", label = "Distance of the calls", min = 50, max = 250, step = 25, default = 100, unit = "%"},
  {id = "time", label = "Time you have", min = 50, max = 250, step = 25, default = 100, unit = "%"},
  {id = "stops", label = "Stops of a bus line", min = 3, max = 12, step = 1, default = 5},
  {id = "pause", label = "Break between two calls", min = 5, max = 120, step = 5, default = 15, unit = "s"},
  {id = "pay", label = "Pay", min = 25, max = 250, step = 25, default = 100, unit = "%"},
  {id = "show", label = "Show the clock", default = true},
  {id = "hours", label = "Length of a shift", min = 0, max = 12, step = 1, default = 4, unit = "h", help = "Hours of the game: four are about 20 minutes by day. 0: until you end it. A call that runs is finished first."},
  {id = "findings", label = "Three questions at the patient", default = true, help = "Blood, breathing, consciousness. All right: half the time. A wrong one makes them worse."},
  {id = "hospital", label = "Drive patients to a hospital", default = true, help = "Those who are badly off ride with you to the nearest of twelve hospitals. Drive calmly."},
  {id = "lines", label = "Bus lines with names", default = true, help = "Fifteen lines along real stops, with a timetable. Without one near you the stops are anywhere on the road."},
  {id = "big", label = "Big call-outs, from rank 3", min = 0, max = 100, step = 10, default = 20, unit = "%", help = "How often a fire or an ambulance call is a big one: a burning car and two injured."},
  {id = "choose", label = "Ask me before each call, from rank 4", default = true},
  {id = "control", label = "Work in the control room, from rank 5", default = false, help = "You send the crews of City services and keep 40 % of the pay. Without City services other crews do it, out of sight."},
  {id = "siren", label = "Siren on the way (in testing)", default = false},
  {id = "kneel", label = "Kneel beside the patient (in testing)", default = false},
}, function(id)
  if id ~= "job" then return end
  jobNow = nil
  if call then clear() end
  nextCall = seconds(3)
end)
page:section("Keys")
page:key("shift", "Start work / end of shift", nil, function() if working then off() else work() end end)
