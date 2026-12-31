-- City jobs: firefighter, paramedic, bus driver and breakdown service, one call after the other. Calls come up on real roads 250 to
-- 700 m away (vh.road_near). Pay goes through the game's own pay-in (vh.cash_add), more with the right vehicle.
--   fire       FIRE::START_SCRIPT_FIRE as the menu's fire gun starts it; out when GET_NUMBER_OF_FIRES_IN_RANGE says none
--              With "A fire that lives" the calls 1 and 5 are those of firejob.lua instead: seats, wind, hose, a crew, a grade
--   patient    medic.lua: somebody hurt, from the alarm to the hand-over at one of the twelve hospitals (hospitals.txt)
--   passengers walk on and off by the game's enter and leave tasks; the lines with names are streets with many stops (lines.txt)
--   breakdown  a car that does not start, one of three causes; a tow truck comes from City services when that is on
--   the station a firefighter's shift can begin and end at one of 17 fire stations, with somebody there (station.lua)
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
local RESCUE = {what = "Fire and ambulance service", need = {grade = 2}}
J.asks{["1"] = RESCUE, ["2"] = RESCUE, ["3"] = {what = "Driving a bus", need = {grade = 2}}}      -- not with a crime in the register
local function barred(k)                         -- why your register keeps you from this job: why and what helps, or nil
  if community.left > 0 then return nil end      -- the court itself sent you
  local ok, why, help = J.let(tostring(k))
  if not ok then return why, help end
end
local F = load(vh.read_file("free.lua"), "=free")()(vh, S)      -- is there room for a car, or does another one stand there
local R                                          -- station.lua, below
local FJ                                         -- firejob.lua: a fire that lives, and what else a fire service is called for
local medic                                      -- medic.lua: the ambulance call
local way                                        -- way.lua: a licence that is gone, the police, a crash, a storm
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
  for try = 1, 20 do
    if try == 13 then near, far = math.min(near, 250), math.min(far, 400) end      -- the game knows roads about 400 m around you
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
  if not p or not n("ENTITY::DOES_ENTITY_EXIST", p) then return end
  if not n("ENTITY::IS_ENTITY_DEAD", p) then
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
    n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0)
  end
  vh.release(p)   -- gone once you are away, also when the mod is switched off. The dead too: they stayed ours, and in the world, until then
end
local function goes(p)                           -- somebody of the call who has nothing more to do with it: on their way, and off its list
  wander(p)
  for i = #call.people, 1, -1 do if call.people[i] == p then table.remove(call.people, i) end end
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
  if call.story then FJ.clear(call) end
  if call.siren then siren(false) end
  medic.clear(call)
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
  vh.task_line("call")                           -- at once: left alone it stood for another second, with the state of a call that is over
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
  stats.done, stats.earned = stats.done + 1, stats.earned + (ok and sum or 0)      -- done is done, also when the wage is still owed to you
  stats.jobs[kind] = (stats.jobs[kind] or 0) + 1
  vh.emit("city_job_done", {})
  vh.store.set("stats", stats)
  J.grown(before)
  onSheet(true, ok and sum, stars and stars < 3)
  J.over{id = tostring(kind), title = title, pay = ok and sum or 0, good = true, stars = stars or 5, since = since}
  return ok, why, sum
end
local function finish(text, pay, stars, spared)      -- without PAY it was not done; spared: and that was nobody's fault
  local bonus, kind, since = pay and rightVehicle(), call and call.kind or 1, call and call.since0
  clear()
  tellRoom()
  nextCall = seconds(math.floor(cfg.pause * way.pause() * (0.6 + math.random() * 0.8)))
  if not pay then
    onSheet(false)
    J.over{id = tostring(kind), title = TITLES[kind], good = false, stars = spared and 0 or 1, since = since, why = spared and "cut short" or nil}
    return vh.notify(text)
  end
  local night, unpaid = J.rank() >= 2 and J.night(), community.left > 0
  local sum = math.max(1, math.min(5000, math.floor(math.min(2000, pay * (bonus and 1.5 or 1)) * (night and 1.5 or 1) * cfg.pay / 100)))
  local ok, why, got = reward(kind, sum, stars, since)
  if unpaid then return vh.notify(text .. " - " .. (community.left > 0 and "community service, " .. community.left .. " more calls" or "your community service is done")) end
  vh.notify(ok and string.format("%s - $%d%s%s", text, got, bonus and " (with the right vehicle)" or "", night and " (night rate)" or "") or (text .. " - not paid yet: " .. tostring(why)))
end
local endShift                                   -- below: the others hear of it, the clothes come off, the sheet is closed
local function noSpawn() working = false; call = nil; endShift(); vh.notify("City jobs: nothing could be placed - is SETTINGS > Labs > experimental spawning ON?") end
local function mark(at, name, colour)
  if call.mark then vh.marker_remove(call.mark) end
  call.mark = vh.marker_add(at, "objective")
  if call.mark then vh.marker_name(call.mark, name); vh.marker_colour(call.mark, colour) end
end

-- A road spot with room for a car OFF metres beside the lane: that place, or a little further along; else another road, and at last none.
local toldFull = -1e9
local function carSpot(near, far, off)
  local why
  for _ = 1, 4 do
    local at, h = roadSpot(near, far)
    if not at then break end
    local _, r, road, taken = F.near(at, math.rad(h or 0), off, 40)
    if road then return road, math.deg(r), flat(road, pos(me())) end
    why = taken
  end
  if not why then return nil end
  vh.log("city-jobs: " .. why)
  nextCall = seconds(30)
  if vh.ticks() - toldFull > 300000 then
    toldFull = vh.ticks()
    vh.notify("City jobs: no room for a call on this road. It tries again in half a minute")
  end
end
-- Far away only the game itself could be asked. Nearer it is looked at once more: on or in another car, it moves to a free place.
local function lookAgain(d)
  local c = call
  if c.looked or not c.road or d > 110 then return end
  c.looked = true
  if not F.under(c.wreck) then return end
  local at, r, road, taken = F.near(c.road, c.r, c.off, 40)
  vh.log("city-jobs: the car stood in another one: " .. (at and string.format("%.0f m on", flat(at, c.at)) or tostring(taken)))
  if not at then return end
  if c.fire then n("FIRE::STOP_FIRE_IN_RANGE", c.at, 12.0); c.fire = false end      -- lit again at the new place
  local h = math.deg(r)
  c.road, c.r, c.at = road, r, beside(road, h, c.off)
  n("ENTITY::SET_ENTITY_COORDS", c.wreck, c.at, false, false, false, false, -1.0)
  n("ENTITY::SET_ENTITY_HEADING", c.wreck, r)
  n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", c.wreck, true, 0, false)
  for i, along in ipairs(c.kind == 4 and {2} or c.kind == 5 and {6, 18} or {}) do
    if alive(c.people[i]) then n("ENTITY::SET_ENTITY_COORDS", c.people[i], beside(road, h, 5.0, along), false, false, false, false, -1.0) end
  end
  if c.mark then vh.marker_move(c.mark, c.at) end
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
  if FJ.on(1) then return FJ.start(1) end
  local at, h, d = carSpot(250, 600, 3.5)
  if not at then return end
  local spot = beside(at, h, 3.5)
  local wreck = burningCar(spot, h)
  if not wreck then return noSpawn() end
  call = {kind = 1, at = spot, road = at, r = math.rad(h or 0), off = 3.5, wreck = wreck, till = seconds((90 + d / 8) * cfg.time / 100), held = 0, people = {}, pay = 250 + d / 3}
  mark(spot, "Fire", "red")
  vh.notify(string.format("Fire service: a car is burning %s away", J.dist(d)))
end
-- On the ground (2026-12-22): asked of a person far away, whose body the game had put to sleep, the task ended the game.
-- So only near you, on foot, not lying there already, and never while the game is paused.
local function layDown(who, here)
  if (vh.has("paused") and vh.paused()) or not alive(who) or flat(pos(who), here) > 45 then return false end
  if not n("PED::IS_PED_ON_FOOT", who) or n("PED::IS_PED_RAGDOLL", who) then return false end
  n("TASK::TASK_KNOCKED_OUT", who, KNOCKED, false)
  return true
end
START[2] = function() return medic.start() end      -- medic.lua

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
-- Who waits there, and the place itself: the road beside the stop. Far away neither can be had yet (call.open), see STEP[3].
local KNOWN = 380
local function waiting(at, h)
  call.waiting = {}
  if call.stop >= call.stops then return end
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
local function stopRoad(stop)
  local at, h = vh.road_near({x = stop.x, y = stop.y, z = stop.z})
  if not at or flat(at, stop) > 60 then return {x = stop.x, y = stop.y, z = stop.z}, 0 end
  return at, h
end
local function nextStop()
  local at, h, d
  local stop = call.route and call.route[call.stop]
  if stop then
    at, h = stopRoad(stop)
    d = flat(at, pos(me()))
  else at, h, d = roadSpot(250, 500) end
  if not at then return false end
  call.at, call.d, call.waiting = at, d, {}
  call.open = stop and d > KNOWN and stop or nil
  if not call.open then waiting(at, h) end
  local time = cfg.time / 100 * way.time(3)
  call.till = seconds((90 + d / 5) * time)
  call.plan, call.early = stop and seconds((25 + d / 9) * time), nil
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
  local at, h, d = carSpot(250, 600, 3.0)
  if not at then return end
  local spot = beside(at, h, 3.0)
  local key = vh.find_model("sultan")
  local car = key and vh.spawn_vehicle(key, spot, math.rad(h or 0))
  if not car then return noSpawn() end
  local who = person(beside(at, h, 5.0, 2))
  call = {kind = 4, at = spot, road = at, r = math.rad(h or 0), off = 3.0, wreck = car, till = seconds((150 + d / 8) * cfg.time / 100), held = 0, people = {who}, pay = 300 + d / 3, cause = math.random(#CAUSES), tries = 0, state = "drive"}
  if who then n("TASK::TASK_STAND_STILL", who, -1) end
  n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, false, true, true)
  if call.cause == 2 then n("VEHICLE::SET_VEHICLE_TYRE_BURST", car, 0, true, 1000.0) end
  if call.cause == 3 then n("VEHICLE::SET_VEHICLE_DOOR_OPEN", car, 4, false, false) end
  mark(spot, "Breakdown", "yellow")
  vh.notify(string.format("Breakdown service: a car does not start, %s away", J.dist(d)))
end
-- Two injured and a fire: both get worse, the one beside the fire faster while it burns.
START[5] = function()
  if FJ.on(5) then return FJ.start(5) end
  local at, h, d = carSpot(300, 600, 3.5)
  if not at then return end
  local spot = beside(at, h, 3.5)
  local wreck = burningCar(spot, h)
  if not wreck then return noSpawn() end
  local a, b = person(beside(at, h, 5.0, 6)), person(beside(at, h, 5.0, 18))
  if not a or not b then vh.delete(wreck); for _, p in ipairs({a, b}) do vh.release(p) end return noSpawn() end
  for _, p in ipairs({a, b}) do n("TASK::TASK_STAND_STILL", p, -1) end
  call = {kind = 5, at = spot, road = at, r = math.rad(h or 0), off = 3.5, wreck = wreck, till = seconds((90 + d / 8) * cfg.time / 100), held = 0, people = {a, b}, pay = 500 + d / 3,
          hurt = {{ped = a, condition = 80, sinks = 1.0, held = 0}, {ped = b, condition = 55, sinks = 0.35, held = 0}}}
  mark(spot, "Big call-out", "red")
  vh.notify(string.format("Big call-out: a burning car and two injured, %s away - who comes first is up to you", J.dist(d)))
end

local STEP = {}
STEP[1] = function(now, p, here)
  if call.story then return FJ.step(now, p, here) end
  local d = flat(here, call.at)
  lookAgain(d)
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
STEP[2] = function(now, p, here) return medic.step(now, p, here) end
local GOT_OFF = 8000                             -- ms after which somebody who got off is let go, door or no door
STEP[3] = function(now, p, here)
  local car = myCar()
  if now > call.till then return finish("Bus: too late - the line was cancelled", call.pay > 0 and call.pay or nil, 1) end
  for i = #(call.left or {}), 1, -1 do           -- who got off: until the end of the line they stood where they were, a dozen stops of them
    local l = call.left[i]
    if not alive(l.ped) or not using(l.ped) or now - l.at > GOT_OFF then goes(l.ped); table.remove(call.left, i) end
  end
  if call.open and flat(here, call.at) < KNOWN then
    local at, h = stopRoad(call.open)
    call.open, call.at = nil, at
    if call.mark then vh.marker_move(call.mark, at) end
    waiting(at, h)
  end
  if call.state == "drive" then
    if not car or flat(here, call.at) > 16 or n("ENTITY::GET_ENTITY_SPEED", car) > 0.7 then return end
    call.state, call.since, call.car = "stop", now, car
    call.pay = call.pay + 25 + #call.riders * (10 + call.d / 40)
    if call.plan then call.late = now > call.plan + 20000 end
    local off = call.stop == call.stops and #call.riders or math.random(0, #call.riders)
    call.left = call.left or {}
    for _ = 1, off do
      local r = table.remove(call.riders, 1)
      if alive(r) then n("TASK::TASK_LEAVE_ANY_VEHICLE", r, 0, 0) end
      call.left[#call.left + 1] = {ped = r, at = now}      -- once they stand outside they go their way (below)
    end
    local seat = 0
    local seats = n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", car)
    for _, w in ipairs(call.waiting) do
      while seat < seats and not n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, seat) do seat = seat + 1 end
      if seat >= seats then goes(w) else n("TASK::TASK_ENTER_VEHICLE", w, car, 12000, seat, 1.5, 1); call.riders[#call.riders + 1] = w; seat = seat + 1 end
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
      if not alive(call.riders[i]) or not using(call.riders[i]) then goes(call.riders[i]); table.remove(call.riders, i) end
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
    return vh.emit("service_ask", {id = c.service, from = ID, kind = "tow", at = {x = c.at.x, y = c.at.y, z = c.at.z}, text = "Broken-down car", car = c.wreck and tostring(c.wreck) or nil, lent = true, to = "asker"})
  end
  if id then c.state, c.held, c.work, c.till = "fix", 0, id, math.max(c.till, vh.ticks() + 60000) end      -- a minute at least, however late you came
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
  if not n("ENTITY::DOES_ENTITY_EXIST", car) then return finish("Breakdown service: the car is gone. Nobody blames you", nil, nil, true) end
  if n("ENTITY::IS_ENTITY_DEAD", car) then return finish("Breakdown service: the car is beyond repair") end
  local d = flat(here, call.at)
  lookAgain(d)
  if call.state == "drive" then
    if now > call.till then return finish("Breakdown service: too late - somebody else helped") end
    if not call.ask and d < 5 and n("PED::IS_PED_ON_FOOT", p) and now - (call.askedAt or -1e9) > 4000 then lookAtCar() end
  elseif call.state == "fix" then
    if d > 6 or not n("PED::IS_PED_ON_FOOT", p) then      -- you drove off: they do not wait for ever
      if now > call.till then finish("Breakdown service: too late - somebody else helped") end
      return
    end
    call.held = call.held + 1
    if call.held == 1 then vh.notify("Breakdown service: stay at the car, you are working on it") end
    if call.held < 24 then return end
    if call.work ~= CAUSES[call.cause].fix then
      call.tries, call.state, call.askedAt = call.tries + 1, "drive", nil
      call.pay = call.pay * 0.7
      call.till = math.max(call.till, now + 60000)      -- time for the other look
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
    if call.truck == "towing" then               -- it hangs at the hook: it goes with them, and the menu takes it away once nobody looks
      call.car2, call.wreck, call.service = call.wreck, nil, nil
      return finish("Breakdown service: the tow truck takes it", call.pay * 0.6, 3)
    elseif call.truck == "working" then
      if now - call.since > (call.hook and 60000 or 6000) then return finish("Breakdown service: the tow truck takes it", call.pay * 0.6, 3) end
    elseif call.truck == "none" or call.truck == "gone" or not call.truck and now - call.since > 1500 or now - call.since > 150000 then
      finish("Breakdown service: a tow truck fetches it later", call.pay * 0.6, 3)
    end
  end
end
STEP[5] = function(now, p, here)
  if call.story then return FJ.step(now, p, here) end
  local d = flat(here, call.at)
  lookAgain(d)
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
  vh.notify(ok and string.format(c.kind.done, sum) or "Control room: not paid yet - " .. tostring(why))
end
local function dropControl()
  if not control then return end
  if control.ask then vh.note_close(control.ask) end
  if control.state == "sent" then vh.emit("service_done", {id = control.id}) end
  control = nil
end

vh.on("service_state", function(_, v)
  if type(v) ~= "table" then return end
  if call and call.service == v.id then call.truck, call.hook = v.state, v.hook == true; if v.state == "working" or v.hook and v.state == "waiting" then call.since = vh.ticks() end end
  if control and control.id == v.id then control.crew = v.state; if v.state == "working" then control.at0 = vh.ticks() end end
end)
vh.on("verdict", function(_, v)                  -- a court's community service: calls without pay
  if type(v) ~= "table" or v.result ~= "community" then return end
  community.left, community.id = math.max(2, math.min(8, community.left + (tonumber(v.days) or 3))), v.id
  vh.store.set("community", community)
  vh.notify("City jobs: community service, " .. community.left .. " calls without pay")
end)

local function grades(s)                         -- what the calls of the fire service were worth, for the sheet
  local list = {}
  for i, l in ipairs(type(s.lines) == "table" and s.lines or {}) do list[i] = {kind = "text", text = l.what .. ", grade " .. l.grade .. ": " .. l.why} end
  return list
end
local function shiftText(s) return string.format("Calls: %d, done well: %d, in a poor time: %d, $%d", s.calls, s.good - s.late, s.late, s.pay) end
local onDuty = false                             -- "job_on": the others offer no second job and send nobody meanwhile
local function duty(on)
  if on == onDuty then return end
  onDuty = on
  vh.emit("job_on", {from = ID, id = "shift", on = on})
end
endShift = function()
  dropControl()
  duty(false)
  FJ.off()
  if sheet and sheet.calls > 0 then
    sheet.day = S.day()
    vh.store.set("sheet", sheet)
    vh.note{kind = "receipt", title = "Sheet of your shift", text = shiftText(sheet), amount = "$" .. sheet.pay, seconds = 12}
  end
  sheet, jobNow = nil, nil
  R.leave()
end

local function broken(why)                       -- a call you leave: it counts for nothing, but the part Work hears of it. why: "arrested", or "cut short": nobody's fault
  local kind, since = call.kind, call.since0
  clear()
  tellRoom()
  onSheet(false)
  J.over{id = tostring(kind), title = TITLES[kind], good = false, stars = 0, since = since, why = why}
end
vh.on_frame(function()
  local now = vh.ticks()
  if call and cfg.show then
    if call.story then FJ.draw(now)
    elseif call.folk and (call.met or call.danger and call.danger.told) then
      local l = medic.line(call)
      if l then vh.task_line("call", l) end
    elseif call.kind == 2 and call.state == "ride" then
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
  FJ.tick(now, math.min(1, (now - nextTick + 250) / 1000))
  nextTick = now - nextTick < 250 and nextTick + 250 or now + 250      -- four looks a second even with slow frames: the work beside a call counts them
  local p = me()
  if not p or n("ENTITY::IS_ENTITY_DEAD", p) then
    if call then clear() tellRoom() onSheet(false) end      -- on the sheet as a call that was not done; Work hears nothing: nobody chose this
    endShift()
    working = false
    vh.notify("City jobs: you were hurt, so your shift is over")      -- until 2026-12-26 it ended without a word
    return
  end
  if (call or control) and vh.has("mission") and vh.mission() == true then      -- a mission began in the middle
    dropControl()
    if call then broken("cut short") end
    nextCall = seconds(20)
    return vh.notify("City jobs: you have something else to do, the call goes to somebody else")
  end
  local car = myCar()
  if car then lastCar = car end
  way.tick(now, car)
  if call then
    call.since0 = call.since0 or now
    local loud = medic.siren(call)               -- a ride with or without the siren, as you chose
    if loud ~= nil and car then siren(loud and flat(pos(p), call.at) > 40)
    elseif cfg.siren and car and (call.kind == 1 or call.kind == 2 or call.kind == 5) then siren(flat(pos(p), call.at) > 40) end
    return STEP[call.kind](now, p, pos(p))
  end
  if control then return controlStep(now) end
  if now < nextCall or n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) > 0 then return end
  if vh.has("mission") and vh.mission() then return end
  nextCall = seconds(10)
  if sheet and (sheet.back or cfg.hours > 0 and S.minute() >= sheet.from + cfg.hours * 60) then
    if R.over(now) then nextCall = seconds(5) return end      -- no more calls, the sheet goes back to the station
    endShift()
    working = false
    return vh.notify("City jobs: your shift is over")
  end
  local kind = job()
  local no = barred(kind)
  if no then                                     -- something new came into the register during the shift
    endShift()
    working = false
    return vh.notify("City jobs: your shift ends here. " .. no)
  end
  if cfg.control and J.rank() >= 5 then return controlCall() end
  kind = way.kind(kind, barred)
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
vh.on("player_spawned", function()
  if call then clear() tellRoom() end; dropControl(); lastCar = nil; R.stop(); FJ.loaded()
  onDuty = false                                 -- a load: the others have forgotten every shift (stage.lua). Ours goes on, so it is said again
  vh.after(1000, function() duty(working) end)
end)
local function arrested()
  if not working then return end
  if call then broken("arrested") end
  working = false
  endShift()
  vh.notify("City jobs: they have you, so your shift is over")
end
vh.on("custody", function(_, v) if type(v) == "table" and v.on == true then arrested() end end)      -- in a cell nobody is on duty
medic = load(vh.read_file("medic.lua"), "=medic")()(vh, {S = S, J = J, ID = ID, hospitals = function() return HOSPITALS end, KNOWN = KNOWN, call = function() return call end, set = function(c) call = c end, cfg = function() return cfg end,
  clear = function() clear() tellRoom() end, finish = finish, noSpawn = noSpawn, mark = mark, roadSpot = function(...) return roadSpot(...) end, beside = beside, person = person, seconds = seconds, siren = siren, kneel = kneel, layDown = layDown,
  lastCar = function() return lastCar end, working = function() return working end, job = job, wait = function(s) nextCall = seconds(s) end})
way = load(vh.read_file("way.lua"), "=way")()(vh, S, {J = J, cfg = function() return cfg end, working = function() return working end, call = function() return call end,
  room = function() return cfg.control and J.rank() >= 5 end, arrested = arrested,
  end_ = function() clear() tellRoom() working = false endShift() end})
local function stopped() duty(false); clear(); tellRoom(); dropControl(); R.stop(); FJ.off() end
vh.on_stop(function() stopped() end)             -- by its name, so that the test can run what a switch-off runs
FJ = load(vh.read_file("firejob.lua"), "=firejob")()(vh, {ID = ID, S = S, J = J, n = n, log = function(text) vh.log("city-jobs: " .. text) end, cfg = function() return cfg end, job = job,
  working = function() return working end, rank = J.rank, sheet = function() return sheet end, call = function() return call end, set = function(c) call = c end, seconds = seconds,
  lastCar = function() return lastCar end, engineCar = function()
    if lastCar and S.there(lastCar) and string.lower(vh.model_name(vh.model_key(lastCar)) or ""):find("firetruk", 1, true) then return lastCar end
  end,
  finish = finish, broken = function(why) broken(why) nextCall = seconds(8) end, noSpawn = noSpawn, carSpot = carSpot, roadSpot = roadSpot, beside = beside, person = person, burningCar = burningCar,
  mark = mark, lookAgain = lookAgain, storm = function() return way.storm() end, station = function() return R.near() end, PEOPLE = PEOPLE, tellRoom = tellRoom})

-- How you come to work ("body" of Needs, said every few seconds; what is switched off there is nil). The careers send you home drunk,
-- and so does the city. In testing: not seen in the game yet.
local body, bodyAt = nil, -1e9
vh.on("body", function(_, v) if type(v) == "table" then body, bodyAt = v, vh.ticks() end end)
local function drunk() return vh.ticks() - bodyAt < 30000 and (tonumber(body.drunk) or 0) >= 40 end
local function work()
  if working then return vh.notify("City jobs: you are at work") end
  if drunk() then jobNow = nil return vh.notify("City jobs: you have been drinking. Sober up first") end
  if S.working() then jobNow = nil return vh.notify("City jobs: first finish the job you are doing") end      -- a job of another mod runs ("job_on")
  local no, help = barred(job())
  if no then
    jobNow = nil
    return vh.notify("City jobs: not as " .. JOBS[job()] .. ". " .. no .. (help and ". " .. help or "") .. ". The breakdown service takes everybody")
  end
  local may, why = way.may()
  if not may then
    jobNow = nil
    return vh.notify("City jobs: " .. why)
  end
  working, nextCall = true, seconds(3)
  duty(true)
  sheet = {from = S.minute(), calls = 0, good = 0, pay = 0, late = 0}
  vh.notify(JOBS[job()] .. ": on duty - wait for the first call")
end
local function off() if call then broken() end; working = false; endShift(); vh.notify("City jobs: off duty") end

local function logs(text) vh.log("city-jobs: " .. text) end
local I = load(vh.read_file("inside.lua"), "=inside")()(vh, {n = n, log = logs})
R = load(vh.read_file("station.lua"), "=station")()(vh, {ID = ID, S = S, J = J, log = logs, D = load(vh.read_file("indoors.lua"), "=indoors")()(vh, {S = S, I = I, log = logs}),
  cfg = function() return cfg end, job = job, working = function() return working end, sheet = function() return sheet end, busy = function() return call ~= nil or control ~= nil end,
  barred = function() return barred(1) end, start = work, stop = off,
  earned = function(sum) stats.earned = stats.earned + sum vh.store.set("stats", stats) end})      -- "Earned" on the page is all the job paid
vh.every(1000, function() if not vh.paused() then R.tick() end end)

-- The part Work: the job of the settings first, then the others.
J.offers(function()
  local list, bus, why = {}, J.may("car")
  for i = 0, 2 do
    local k = (cfg.job - 1 + i) % #JOBS + 1
    local no, help = barred(k)
    if not no and not bus and (k == 3 or cfg.way) then no = why end
    list[#list + 1] = {id = tostring(k), title = JOBS[k], pay = k == 3 and 450 or 400, minutes = k == 3 and 8 or 4, need = help or k == 3 and "A bus or a car with three free seats" or "Any car, the right one pays more", ok = not no, why = no}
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
  local items = s and grades(s) or {}
  table.insert(items, 1, s and {kind = "text", text = shiftText(s)})
  items[#items + 1] = {kind = "text", text = J.rankText()}
  if s then vh.emit("docs", {from = ID, list = {{id = "sheet", name = "Sheet of your last shift", group = "Work", sub = "$" .. s.pay, items = items}}}) end
end)

local page = vh.page("City jobs")
page:section("Status")
page:status("Now", function()
  if not working then return "Off duty" end
  if sheet and sheet.back then return "Back to the station with your sheet" end
  if control then return control.state == "ask" and "The control room asks" or "A crew is on its way" end
  if not call then return "Waiting for a call" end
  if call.folk then return medic.now(call) end
  if call.kind == 2 and call.state == "ride" then return "To the hospital" end
  if call.story then return FJ.text() end
  return ({"A fire to put out", "A patient to help", string.format("Stop %d of %d", call.stop or 1, call.stops or 1), "A car that does not start", "A fire and two injured"})[call.kind]
end)
page:status("Distance", function() return call and J.dist(flat(pos(me()), call.at)) or "-" end)
page:status("Vehicle", function() return rightVehicle() and "The right one: half as much again" or "Not the job's own" end)
page:help("Fire engine, ambulance or bus: VEHICLE > Garage > Police and service version.")
page:status("Calls done", function() return string.format("%d fires, %d patients, %d bus lines", stats.jobs[1] or 0, stats.jobs[2] or 0, stats.jobs[3] or 0) end)
page:status("And", function() return string.format("%d breakdowns, %d big call-outs, %d from the control room", stats.jobs[4] or 0, stats.jobs[5] or 0, stats.jobs[6] or 0) end)
page:status("Earned", function() return "$" .. stats.earned end)
page:status("Rank", J.rankText)
page:help("Rank 2: night rate. Rank 3: big call-outs, and a second colleague with the fire service. Rank 4: you are asked before each call. Rank 5: the control room.")
page:status("Fire engine", function() return FJ.B.gearText() end)
page:status("This shift", function() return sheet and shiftText(sheet) or "-" end)
page:status("Your register", function() return barred(job()) or "nothing against this job" end)
page:help("With a crime in your register there is no fire, ambulance or bus work, as long as it counts. The breakdown service takes everybody.")
page:status("Community service", function() return community.left > 0 and community.left .. " calls without pay" or "none" end)
medic.rows(page)
page:section("Work")
page:action("Start work", work)
page:action("Skip this call", function() if call then broken(); nextCall = seconds(4); vh.notify("City jobs: call handed on") end end)
page:action("End of shift", off)
page:status("Fire station", R.text)
page:action("Lead me to the nearest fire station", function()
  local q = R.near()
  if q then vh.emit("guide_to", {name = q.name, x = q.x, y = q.y, z = q.z, from = ID}) end
end)
page:help("In testing. A firefighter's shift that begins and ends at a station brings a tenth on top. Needs Map markers for the way.")
cfg = page:settings({
  {id = "job", label = "Job", section = "Settings", options = JOBS, default = 1, was = old.job,
   help = "Fire: walk round it, give orders, put it out. Patient: stand by them for 5 s. Bus: stop within 16 m of the marker."},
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
  {id = "station", label = "Somebody at the fire station", default = true, help = "In testing. While your job is firefighter a station officer waits at the fire stations, inside when the doors are open. Begin and end your shift with them. Off: only the buttons above."},
  {id = "way", label = "A licence, the police and storms on duty (in testing)", default = true, help = "Every job at the wheel asks for a licence, and ends when it is gone. While an officer talks to you your time stands still. A storm brings more calls. Off: only the bus asks for a licence."},
  {id = "alive", label = "A fire that lives (in testing)", default = true, help = "Several places burn, grow and jump with the wind. First look, first order, then hose or extinguisher, and a grade. Off: stand close for six seconds."},
  {id = "others", label = "Fire calls that are no fire (in testing)", min = 0, max = 100, step = 10, default = 40, unit = "%", help = "Somebody trapped in a car, a smell of gas, a false alarm, the alarm of a shop. Trees on the road come with storms."},
  {id = "cause", label = "What lit the fire (in testing)", default = true, help = "Three traces after the fire, then your report. Somebody who lights fires comes back to the same part of town, and with the third one you can find them."},
  {id = "firecrew", label = "A crew with you (in testing)", default = true, help = "One colleague, two from rank 3 on. They ride in your fire engine, or are there already. Each carries out one order at a time."},
  {id = "firekit", label = "Clothes of the fire service (in testing)", default = true, help = "On with the shift, off after it. They keep heat and smoke away. What you wear yourself comes back."},
  {id = "care", label = "Real cases at the patient (in testing)", default = true, help = "Look, ask, measure and treat out of your bag, then decide: home, hospital or another ambulance. Off: the three questions, or just standing beside them."},
  {id = "after", label = "The day after (in testing)", default = true, help = "The doctor asks you what it was and what you gave. A day later you hear what became of them, by letter or in the street."},
  {id = "people", label = "Not everybody is easy (in testing)", default = true, help = "Somebody refuses, somebody is angry, a relative stands in the way, and one person rings again and again."},
  {id = "scenes", label = "Unsafe places, several hurt, calls of the city (in testing)", default = true, help = "Wait at the corner until it is safe, sort before you treat, and take calls from incidents of City services."},
  {id = "drugs", label = "Cases with alcohol and drugs", default = true},
  {id = "siren", label = "Siren on the way (in testing)", default = false},
  {id = "kneel", label = "Kneel beside the patient (in testing)", default = false},
}, function(id)
  if id ~= "job" then return end
  jobNow = nil
  if call then broken() vh.notify("City jobs: call handed on") end      -- as "Skip this call": the others hear that it is over
  nextCall = seconds(3)
end)
page:section("Keys")
page:key("shift", "Start work / end of shift", nil, function() if working then off() else work() end end)
