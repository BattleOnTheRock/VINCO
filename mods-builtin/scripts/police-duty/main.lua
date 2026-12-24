-- Police duty: go on duty and the radio sends you after suspects nearby. A suspect runs: make them stop by aiming at
-- them or catching up on foot, keep them covered and they give up - then you cuff them and a patrol picks them up. Some
-- are armed and fight back, some flee in a car: box them in or make them crash, and they get out and run. "Backup" sends
-- two officers. Every ten arrests raise your rank and your pay. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on
-- in MODS > Library. Suspects are spawned, so SETTINGS > Labs > experimental spawning must be ON. Wear a uniform first
-- if you like: ME > Look > Uniforms. Untested in game.
-- duty.lua: calm calls, traffic stops of your own, the report after an arrest, shifts from a station, and what a rank opens.

local MODELS = {
  "a_m_y_aa_streetwear_casual_mixed_mid_00", "a_m_y_aa_hiphop_casual_mixed_mid_00",
  "a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_motocrosscity_casual_mixed_mid_00",
}
local UNARMED = {
  {text = "a shoplifter running from a store", pay = 300}, {text = "a car thief on foot", pay = 400},
  {text = "a pickpocket working the crowd", pay = 320}, {text = "someone who broke parole", pay = 450},
}
local ARMED = {
  {text = "a mugger with a knife", armed = "weapon_knife", pay = 550},
  {text = "an armed robbery suspect", armed = "weapon_pistol", pay = 800},
}
local CHASE = {
  {text = "a stolen car refusing to stop", pay = 900, car = "sultan"}, {text = "a street racer on the run", pay = 1000, car = "buffalo6"},
  {text = "a getaway car from a robbery", pay = 1300, car = "dominator7", armed = "weapon_pistol"},
}
local FLEE_STYLE = 1074528293       -- the menu's Auto-drive "rushed" style: overtakes, runs red lights
local arrests = vh.store.get("arrests", 0)
local earned = vh.store.get("earned", 0)
local chases = vh.store.get("chases", 0)
local escaped = vh.store.get("escaped", 0)
local RANKS = {"Officer", "Senior officer", "Corporal", "Sergeant", "Lieutenant", "Captain"}
local cfg
local onDuty = false
local officers = {}   -- the backup that is on its way or on scene
local call            -- {suspect, car, mark, kind, started, covered, state}
local nextCall = 0
local nextTick = 0

local function n(name, ...) return vh.native(name, ...) end
local function myPed() return n("PLAYER::PLAYER_PED_ID") end
local function posOf(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function dist(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end
local function alive(e) return e and n("ENTITY::DOES_ENTITY_EXIST", e) and not n("ENTITY::IS_ENTITY_DEAD", e) end
local function inCar(p) return n("PED::GET_VEHICLE_PED_IS_USING", p, false) end
local function distText(d)
  if vh.units() == "imperial" then return string.format("%d yd", math.floor(d * 1.0936)) end
  return string.format("%d m", math.floor(d))
end

local function rank() return math.min(#RANKS, 1 + arrests // 10) end
-- The cuffed ones: the patrol car of Better Life > City services fetches them, or the backup leads them off (arrest.lua).
local arrest = load(vh.read_file("arrest.lua"), "=arrest")()(vh, {n = n, log = function(text) vh.log("police-duty: " .. text) end, from = "police-duty", release = function(e) return vh.release(e) end})
local function release(p)          -- done with them: they walk off and are gone once you are away
  if not p or not n("ENTITY::DOES_ENTITY_EXIST", p) then return end
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
  if not n("ENTITY::IS_ENTITY_DEAD", p) and not inCar(p) then n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0) end
  vh.release(p)
end
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, "police-duty")
local U                                           -- duty.lua, loaded further down
local function schedule() nextCall = vh.ticks() + math.floor(cfg.every * 60000 * (0.7 + math.random() * 0.6)) end

local function close(text, keepSuspect)
  if call.mark then vh.marker_remove(call.mark) end
  if call.car then vh.release(call.car) end
  if keepSuspect and arrest.take(call.suspect, {mine = true, cops = officers, copsMine = true}) then officers = {} else release(call.suspect) end   -- cuffed: until the patrol has them
  for _, o in ipairs(officers) do release(o) end
  officers = {}
  call = nil
  schedule()
  if text then vh.notify(text) end
end
local function away(text) escaped = escaped + 1; vh.store.set("escaped", escaped); close(text) end

local function pay(amount, what)
  local plain = math.min(5000, math.floor(amount * (1 + 0.1 * (rank() - 1)) * (call.backup and 0.75 or 1) * cfg.pay / 100))   -- backup takes a quarter
  amount = math.min(5000, S.wage(plain))           -- as Economy's money balance weighs it
  local before = rank()
  local ok, why = vh.cash_add(math.max(1, amount))
  arrests = arrests + 1
  vh.store.set("arrests", arrests)
  if call.chase then chases = chases + 1; vh.store.set("chases", chases) end
  if ok then
    earned = earned + amount
    vh.store.set("earned", earned)
    vh.emit("income", {from = "police-duty", what = "an arrest", sum = math.max(1, amount), kind = "wage"})
  end
  vh.emit("police_arrest", {})
  local facts = {what = call.kind.text, car = call.chase, armed = call.kind.armed ~= nil, pay = plain}
  local asks = not call.kind.quick and not n("ENTITY::IS_ENTITY_DEAD", call.suspect)      -- a traffic stop and a dead suspect need no report
  if not n("ENTITY::IS_ENTITY_DEAD", call.suspect) then S.deed("arrest", {points = 1, seen = "witness"}) end
  close(ok and string.format("Police duty: %s - $%d", what, amount) or ("Police duty: " .. what .. ", not paid - " .. tostring(why)), true)
  if rank() > before then vh.notify("Police duty: promoted to " .. RANKS[rank()] .. " - 10 % more pay") end
  if asks then U.report(facts) end
end

local function flee(s, me)
  if call.kind.armed then n("TASK::TASK_COMBAT_PED", s, me, 0, 0, 0, 0) else n("TASK::TASK_FLEE_PED", s, me, 0, 0) end
  n("PED::SET_PED_KEEP_TASK", s, true)
end
local function noOne() schedule(); vh.notify("Police duty: no suspect could be placed - is SETTINGS > Labs > experimental spawning ON?") end
local function begin(kind, suspect, car, text)
  n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", suspect, true, true)
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", suspect, true)
  call = {suspect = suspect, car = car, chase = car ~= nil, kind = kind, started = vh.ticks(), covered = 0, state = car and "driving" or "running"}
  call.mark = vh.marker_add_for(car or suspect, "objective")
  if call.mark then vh.marker_colour(call.mark, "red"); vh.marker_name(call.mark, "Suspect") end
  if kind.armed then vh.give_weapon(suspect, kind.armed) end
  vh.notify("Dispatch: " .. kind.text .. ", " .. text .. " - marked on the map")
end
local function chase(me, key)
  local p = posOf(me)
  local a = math.random() * 2 * math.pi
  local at, h = vh.road_near({x = p.x + math.cos(a) * cfg.near * 1.5, y = p.y + math.sin(a) * cfg.near * 1.5, z = p.z})
  if not at or math.abs(at.z - p.z) > 25 then return false end
  local kind = CHASE[math.random(#CHASE)]
  local model = vh.find_model(kind.car)
  local car = model and vh.spawn_vehicle(model, {x = at.x, y = at.y, z = at.z + 0.5}, math.rad(h or 0))
  if not car then return false end
  local who = vh.spawn_ped(key, {x = at.x, y = at.y, z = at.z + 1.5}, math.rad(h or 0))
  if not who then vh.delete(car); return false end
  n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", car, true, true)
  n("PED::SET_PED_INTO_VEHICLE", who, car, -1)
  n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, true, true, false)
  n("PED::SET_DRIVER_ABILITY", who, 0.9)
  n("PED::SET_DRIVER_AGGRESSIVENESS", who, 0.8)
  begin(kind, who, car, distText(dist(p, at)) .. " away")
  n("TASK::TASK_VEHICLE_DRIVE_WANDER", who, car, 30.0, FLEE_STYLE, false)
  n("PED::SET_PED_KEEP_TASK", who, true)
  return true
end
local function dispatch()
  if call or U.case or U.stop then return vh.notify("Police duty: finish the current call first") end
  local me = myPed()
  if not me or n("ENTITY::IS_ENTITY_DEAD", me) then return end
  local key = vh.find_model(MODELS[math.random(#MODELS)])
  if not key then return noOne() end
  if inCar(me) and math.random(100) <= cfg.chases and chase(me, key) then return end
  local list = math.random(100) <= cfg.armed and ARMED or UNARMED
  local kind = list[math.random(#list)]
  local p = posOf(me)
  local a = math.random() * 2 * math.pi
  local r = cfg.near * (0.8 + math.random() * 0.4)
  local at = {x = p.x + math.cos(a) * r, y = p.y + math.sin(a) * r, z = p.z + 2.0}
  local suspect = vh.spawn_ped(key, at, a)
  if not suspect then return noOne() end
  n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", suspect, true)
  begin(kind, suspect, nil, distText(r) .. " from you")
  flee(suspect, me)
end

-- What duty.lua asks and does through this file.
local H = {n = n, cfg = setmetatable({}, {__index = function(_, k) return cfg[k] end}), rank = rank, ranks = RANKS, schedule = schedule}
function H.call() return call end
function H.close(text) if call then close(text) end end
function H.arrests() return arrests end
function H.earn(sum) earned = earned + sum; vh.store.set("earned", earned) end
local dutyRow, page
function H.duty(on)
  onDuty = on
  vh.store.set("on_duty", on)
  if dutyRow then page:set(dutyRow, on) end
  if on then schedule() else nextCall = 0 end
end
function H.arrest(who, kind)                      -- somebody of a traffic stop: out of the car, hands up, and from there as every arrest
  kind.quick = true
  begin(kind, who, nil, "right beside you")
  n("TASK::TASK_LEAVE_ANY_VEHICLE", who, 0, 0)
  call.state, call.covered = "hands up", vh.ticks() + 2000
  local mine = call
  vh.after(2500, function() if call == mine and call.state == "hands up" and alive(who) then n("TASK::TASK_HANDS_UP", who, -1, myPed(), -1, 0) end end)
end
U = load(vh.read_file("duty.lua"), "=duty")()(vh, H, S)

local function backup()
  if not call then return vh.notify("Police duty: no call") end
  if call.backup then return vh.notify("Police duty: backup is already on its way") end
  if not alive(call.suspect) then return end
  local key = vh.find_model("s_m_x_ca_policeambient_00")
  local p = posOf(call.suspect)
  for i = 0, 1 do
    local o = key and vh.spawn_ped(key, {x = p.x + 25, y = p.y + i * 1.5, z = p.z + 1.0}, 0)
    if o then
      n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", o, true)
      n("TASK::TASK_ARREST_PED", o, call.suspect)
      officers[#officers + 1] = o
    end
  end
  if #officers == 0 then return vh.notify("Police duty: nobody is free right now") end
  call.backup = true
  vh.notify("Police duty: two officers are with you (a quarter less pay)")
end

-- The car chase: they drive until you box them in, they crash or the car gives up; then they get out and run.
local function follow(s, me, d, now)
  if not n("ENTITY::DOES_ENTITY_EXIST", call.car) or not inCar(s) then
    call.state, call.started = "running", now
    if call.mark then vh.marker_remove(call.mark) end
    call.mark = vh.marker_add_for(s, "objective")
    if call.mark then vh.marker_colour(call.mark, "red") end
    flee(s, me)
    return vh.notify("Police duty: they are out of the car and run - after them")
  end
  if d > 400 then return away("Police duty: the car got away") end
  if now - call.started > 420000 then return away("Police duty: the call timed out") end
  local slow = n("ENTITY::GET_ENTITY_SPEED", call.car) < 2.5
  if slow and d < 20 then call.stuck = (call.stuck or 0) + 1 else call.stuck = 0 end
  local engine = n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", call.car) or 1.0   -- 0 to 1 in this game (1.0 minus the engine's damage)
  if call.stuck >= 8 or (engine > 1.5 and engine / 1000 or engine) < 0.15 then
    if now < (call.nextOut or 0) then return end
    call.nextOut = now + 2500
    n("VEHICLE::BRING_VEHICLE_TO_HALT", call.car, 3.0, 2, false, false)
    n("TASK::TASK_LEAVE_ANY_VEHICLE", s, 0, 0)
  end
end

vh.on_frame(function()
  local now = vh.ticks()
  if now < nextTick then return end
  nextTick = now + 250
  local me = myPed()
  if not call then
    if onDuty and nextCall > 0 and now >= nextCall and me and not U.case and not U.stop and vh.mission() ~= true and n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) == 0 then
      if cfg.calm > 0 and math.random(100) <= cfg.calm then
        schedule()
        vh.after(0, function() if not U.calm() and not call and not U.case and not U.stop then dispatch() end end)      -- nobody could be placed: a suspect instead
      else dispatch() end
    end
    return
  end
  if not me or n("ENTITY::IS_ENTITY_DEAD", me) then return close("Police duty: you are down - the call goes to another unit") end
  local s = call.suspect
  if not n("ENTITY::DOES_ENTITY_EXIST", s) then return close("Police duty: the suspect is gone") end
  if n("ENTITY::IS_ENTITY_DEAD", s) then
    if call.kind.armed then return pay(math.floor(call.kind.pay / 2), "armed suspect stopped (dead)") end
    return close("Police duty: the suspect died - no pay for an unarmed one")
  end
  local d = dist(posOf(me), posOf(s))
  if call.state == "driving" then return follow(s, me, d, now) end
  if d > 250 then return away("Police duty: the suspect got away") end
  if now - call.started > 240000 then return away("Police duty: the call timed out") end
  local aiming = n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", n("PLAYER::GET_PLAYER_INDEX"), s)
  if call.state == "running" then
    if (aiming and d < 25) or (d < 3 and n("PED::IS_PED_ON_FOOT", me)) or U.dog(d, call, now) then
      n("TASK::CLEAR_PED_TASKS", s, true, false)
      n("TASK::TASK_HANDS_UP", s, -1, me, -1, 0)
      call.state = "hands up"
      call.covered = now
      vh.notify("Police duty: hands up! Keep them covered and walk up to cuff them")
    end
  elseif call.state == "hands up" then
    if d > 30 then
      call.state = "running"
      flee(s, me)
      return vh.notify("Police duty: you let them go too far - they run again")
    end
    if d < 2.5 and n("PED::IS_PED_ON_FOOT", me) and now - call.covered > 1500 then
      n("TASK::CUFF_PED", s)
      return pay(call.kind.pay, "suspect arrested")
    end
  end
end)
vh.on("player_spawned", function() arrest.stop("the game was loaded"); U.halt() end)
vh.on_stop(function() if call then close() end; arrest.stop(); U.halt(); U.save() end)
vh.every(1000, function() U.tick(vh.ticks()) end)

local function giveUp()
  if U.case then U.over("handed back"); return vh.notify("Police duty: call handed back") end
  if U.stop then U.stopOver("handed back"); return vh.notify("Police duty: they drive on") end
  if not call then return vh.notify("Police duty: no call") end
  close("Police duty: call handed back")
end
page = vh.page("Police duty")
page:section("Status")
page:status("Call", function()
  if call then return ({driving = "Car chase", running = "Suspect on the run", ["hands up"] = "Cuff them"})[call.state] or "-" end
  if U.case then return "A calm call: look for the marker" end
  if U.stop then return U.stop.state == "stopping" and "Traffic stop: they pull over" or "Traffic stop: walk to the window" end
  if not onDuty then return "Off duty" end
  return string.format("Next one in about %d s", math.max(0, (nextCall - vh.ticks()) // 1000))
end)
page:status("Suspect", function() return call and alive(call.suspect) and (distText(dist(posOf(myPed()), posOf(call.suspect))) .. " away") or "-" end)
page:status("Last arrest", arrest.text)
page:help("With Better Life > City services a patrol car fetches them. Otherwise your backup leads them away on foot, or they are gone once you are away. In testing.")
page:status("Rank", function() return RANKS[rank()] .. (rank() < #RANKS and string.format(" (%d to the next)", 10 - arrests % 10) or "") end)
page:status("Arrests", function() return string.format("%d, %d after a car chase", arrests, chases) end)
page:status("Got away", function() return escaped end)
page:status("Earned", function() return "$" .. earned end)
page:status("Standing", function() return U.my.standing .. " of 100" end)
page:help("Right decisions lift it, mistakes cost. Under 30, or with something open in your own record, the tasks of the higher ranks stay closed.")
page:section("Duty")
onDuty = vh.store.get("on_duty", false)
dutyRow = page:toggle("On duty", onDuty, function(x)
  onDuty = x
  vh.store.set("on_duty", x)
  if x then schedule(); vh.notify("Police duty: on duty - wait for the radio")
  else nextCall = 0; vh.notify("Police duty: off duty") end
end)
page:help("The radio calls you by itself. Not while the police are after you.")
page:action("Call me now", dispatch)
page:action("Send backup (two officers)", backup)
page:help("Two officers come to the suspect and arrest them with you. A quarter less pay.")
page:action("Give up this call", giveUp)
page:action("A calm call now", function() vh.after(0, function() if not U.calm() then vh.notify("Police duty: no calm call right now") end end) end)
page:help("Two people who quarrel, a shoplifter, somebody missing, a car on the wrong spot, somebody who needs help. Listen first, then decide.")
page:section("A shift")
page:status("Shift", function()
  local x = U.shift()
  return x and string.format("%d of 15 min, %d well done, %d mistakes", math.min(15, (vh.ticks() - x.since) // 60000), x.good, x.bad) or "none"
end)
page:action("Way to the nearest station", function()
  local p = myPed()
  local at = p and U.nearest(posOf(p))
  if at then vh.emit("guide_to", {name = at.name, x = at.x, y = at.y, z = at.z, from = "police-duty"}) end
end)
page:action("End the shift here", function() if U.shift() then U.finish() else vh.notify("Police duty: you are not on a shift") end end)
page:help("A shift begins and ends at one of 20 police stations and lasts 15 real minutes. It pays by the minute, on top of the calls.")
page:section("What a rank opens")
page:action("Stop the car ahead", function() U.flash() end)
page:help("From Senior officer on. Drive up behind somebody, press this, walk to the window and read the papers. A mistake costs standing.")
page:action("Take over a case", function() U.investigate() end)
page:help("From Corporal on, one a day. The mod Cases has it.")
page:info("From Sergeant on your dog holds somebody who runs, when Pet dog is with you.")
page:action("My checkpoint: build or take away", function() vh.after(0, U.checkpoint) end)
page:help("From Lieutenant on. In testing, and off below.")
page:action("Another unit takes this call", function() U.delegate() end)
page:help("As Captain. A third of the pay.")
cfg = page:settings({
  {id = "every", label = "A call about every", section = "Settings", min = 0.5, max = 10, step = 0.5, default = 2, unit = "min"},
  {id = "armed", label = "Armed suspects", min = 0, max = 100, step = 10, default = 50, unit = "%", help = "They shoot or stab instead of running."},
  {id = "chases", label = "Car chases", min = 0, max = 100, step = 10, default = 30, unit = "%", help = "Only while you sit in a vehicle yourself. Box the car in or make it crash: then they get out and run."},
  {id = "near", label = "Distance of a call", min = 30, max = 150, step = 10, default = 60, unit = "m"},
  {id = "pay", label = "Pay", min = 25, max = 300, step = 25, default = 100, unit = "%", help = "100 % is $300 to $1,300 an arrest, 10 % more for each rank."},
  {id = "calm", label = "Calm calls", min = 0, max = 100, step = 10, default = 40, unit = "%", help = "How many of the radio's calls are no hunt."},
  {id = "report", label = "A report after an arrest", default = true, help = "Three questions about what you saw. Two hours of the game later the verdict: all right brings four tenths more."},
  {id = "station", label = "Offer a shift at every station", default = true, help = "Off: only when you took it from the job board."},
  {id = "siren", label = "The siren on my car", section = "In testing", default = false, help = "The key below switches it. Whether the game plays it on an ordinary car has not been seen."},
  {id = "checkpoint", label = "A checkpoint of my own", default = false, help = "Four cones at the road where you stand. One car after the other stops for you."},
}, function(id, on) if id == "siren" and not on then U.siren(false) elseif id == "checkpoint" and not on then U.pointOver("switched off") end end)
page:section("Keys")
page:key("call", "Call me now", nil, dispatch)
page:key("backup", "Send backup", nil, backup)
page:key("flash", "Stop the car ahead", nil, function() U.flash() end)
page:key("siren", "Siren on my car", nil, function() U.siren(not U.sirenOn()) end)
if onDuty then schedule() end
