-- Police duty: go on duty and the radio sends you after suspects nearby. A suspect runs: make them stop by aiming at
-- them or catching up on foot, keep them covered and they give up - then you cuff them and a patrol picks them up. Some
-- are armed and fight back, some flee in a car: box them in or make them crash, and they get out and run. "Backup" sends
-- two officers. Every ten arrests raise your rank and your pay. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on
-- in MODS > Library. Suspects are spawned, so SETTINGS > Labs > experimental spawning must be ON.
-- duty.lua: calm calls, traffic stops of your own, the report after an arrest, shifts from a station, and what a rank opens.
-- more.lua: loud music at night and a drunk at a car. k9.lua: your dog holds and sniffs (in testing).
-- stun.lua: the stun gun (in testing). car.lua: the backup in a patrol car (in testing). search.lua: what the arrested ones carry. book.lua: your last cases and the awards.
-- scene.lua, nature.lua: a call with a witness and somebody who walks among others, and what your words do (in testing).
-- city.lua: what needs more than one service, with City services in the middle (in testing).
-- truth.lua, stories.lua: a call with two sides, and one of them may lie (in testing).
-- charges.lua: what somebody is charged with, and what the court makes of it (in testing).
-- area.lua: the circle in which somebody is looked for (in testing).
-- steps.lua, sober.lua: what you may do at a traffic stop before you decide, and what they may do (in testing).
-- order.lua: an arrest from a distance, one step after the other (in testing).
-- front.lua: what happens in the street right in front of you is your work (in testing).
-- crew.lua: orders to your backup, and the one place that says who an officer belongs to (in testing).
-- asks.lua: questions to somebody in cuffs while the patrol car is on its way (in testing).
-- twist.lua: calls that turn out differently, without anybody else in them (in testing).
-- radar.lua: how fast the car ahead of you is, on patrol (in testing).
-- block.lua: half a roadblock ahead of the car you chase (in testing).
-- check.lua: the car you look at, what it is and whether something is on file (in testing).
-- lookout.lua: the radio describes a car, and you stop one that fits (in testing). describe.lua: what somebody would say about a car.
-- move.lua, aside.lua: a stopped car that stands in the way is sent to a better place (in testing).
-- arc.lua: a shift with a word at the desk, two calls at once, a last one, and what became of them (in testing).
-- inquiry.lua: an officer from inside asks after a shot (in testing).
-- known.lua: who got away stays on a list, and a chase that hurts others can be broken off (in testing).
-- ride.lua: looks after a suspect in the patrol car until it has left with them.
-- bring.lua: somebody in cuffs whom you take to the station yourself. kit.lua: the uniform and the car of a shift (both in testing).

local MODELS = {
  "a_m_y_aa_streetwear_casual_mixed_mid_00", "a_m_y_aa_hiphop_casual_mixed_mid_00",
  "a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_motocrosscity_casual_mixed_mid_00",
}
local UNARMED = {
  {text = "a shoplifter running from a store", act = "theft", pay = 300, has = {"goods", "goods", "phone", "nothing"}},      -- has: what a search may find (search.lua)
  {text = "a car thief on foot", act = "cartheft", pay = 400, has = {"tools", "tools", "phone", "nothing"}},
  {text = "a pickpocket working the crowd", act = "theft", pay = 320, has = {"wallet", "wallet", "phone", "nothing"}},
  {text = "someone who broke parole", act = "warrant", warrant = true, pay = 450, has = {"tools", "wallet", "phone", "nothing"}},
}
local ARMED = {
  {text = "a mugger with a knife", act = "robbery", armed = "weapon_knife", pay = 550},
  {text = "an armed robbery suspect", act = "robbery", armed = "weapon_pistol", pay = 800},
}
local CHASE = {
  {text = "a stolen car refusing to stop", act = "cartheft", pay = 900, car = "sultan"}, {text = "a street racer on the run", act = "race", pay = 1000, car = "buffalo6"},
  {text = "a getaway car from a robbery", act = "robbery", pay = 1300, car = "dominator7", armed = "weapon_pistol"},
}
local DRIVES = {rush = 1074528293, calm = 786603}      -- how somebody drives, for all files of this mod: past the others and red lights (the menu's Auto-drive "rushed"); by the rules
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
local function release(p)          -- done with them: they walk off and are gone once you are away
  if not p or not n("ENTITY::DOES_ENTITY_EXIST", p) then return end
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
  if not n("ENTITY::IS_ENTITY_DEAD", p) and not inCar(p) then n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0) end
  vh.release(p)
end
-- Whoever sits in the patrol car stays ours until it has left with them (ride.lua).
local ride = load(vh.read_file("ride.lua"), "=ride")()(vh, {n = n, log = function(text) vh.log("police-duty: " .. text) end, release = release})
-- The cuffed ones: the patrol car of Better Life > City services fetches them, or the backup leads them off (arrest.lua).
local arrest = load(vh.read_file("arrest.lua"), "=arrest")()(vh, {n = n, log = function(text) vh.log("police-duty: " .. text) end, from = "police-duty", release = function(e) return ride.watch(e) or vh.release(e) end})
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, "police-duty")
local F = load(vh.read_file("free.lua"), "=free")()(vh, S)      -- is there room for a car, or does another one stand there
local U, C, Q, B, Z, T, X                           -- duty.lua, car.lua, search.lua, book.lua, stun.lua, bring.lua and scene.lua, loaded further down
local H                                             -- what they ask and do through this file
local function schedule() nextCall = vh.ticks() + math.floor(cfg.every * 60000 * (0.7 + math.random() * 0.6)) end

-- Somebody badly hurt goes to the hospital first (part Hospital). on(state): "none", or what the medics are at; nobody answers: "none" too.
local cares, caresNo = {}, 0
local MEDICS_WAIT = 240000                        -- ms an ambulance that said it comes is waited for
local function medics(ped, hurt, on)
  vh.emit("first_aid_ask", {from = "police-duty", who = tostring(ped)})      -- Injuries: until the ambulance is there you may give first aid yourself
  if not vh.better or not vh.better.running or not vh.better.running("hospital") then return on("none") end
  caresNo = caresNo + 1
  local id, p = "police-duty:care:" .. caresNo, posOf(ped)
  cares[id] = on
  vh.emit("hospital_ask", {id = id, from = "police-duty", who = "person", ped = tostring(ped), ours = true, hurt = hurt, at = {x = p.x, y = p.y, z = p.z}})
  vh.after(1500, function() if cares[id] == on then cares[id] = nil; on("none") end end)      -- once somebody has answered, "heard" stands there
end
vh.on("hospital_state", function(_, v)
  local on = type(v) == "table" and cares[v.id]
  if not on then return end
  local fn = type(on) == "table" and on.fn or on
  cares[v.id] = v.state ~= "none" and v.state ~= "over" and {fn = fn} or nil
  fn(v.state)
end)
local function handOver(who, cops)                -- cuffed: until the patrol has them
  local function patrol()
    if alive(who) and arrest.take(who, {mine = true, cops = cops, copsMine = true}) then H.crew.hand(who, cops) return H.asks.begin(who) or T.offer(who) end
    release(who)
    for _, o in ipairs(cops) do release(o) end
  end
  if not alive(who) then return patrol() end
  local hp, most = n("ENTITY::GET_ENTITY_HEALTH", who) or 0, math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", who, false) or 1)
  if hp <= 0 or hp / most >= 0.5 then return patrol() end
  local left, waits
  medics(who, math.floor(100 - hp / most * 100), function(state)      -- shot, but alive: the ambulance comes before the patrol car
    if left then return end
    if state == "none" or state == "over" then left = true return patrol() end
    if state == "coming" then
      if not waits then                          -- no further word, such as Hospital switched off on the way: the patrol car after all
        waits = true
        vh.after(MEDICS_WAIT, function() if not left then left = true; vh.log("police-duty: no ambulance came for them: the patrol car") patrol() end end)
      end
      n("TASK::TASK_STAND_STILL", who, 90000)
      return vh.notify("Police duty: they are hurt. An ambulance fetches them, and they stay under arrest")
    end
    left = true                                  -- the medics have them
    vh.release(who)
    for _, o in ipairs(cops) do release(o) end
  end)
end
-- The one way out of a call. arrested: the suspect is not let go; hold(who, cops) may keep them for a search first and answers true then.
local function close(text, arrested, hold)
  if call.mark then vh.marker_remove(call.mark) end
  if call.car then vh.release(call.car) end
  H.tackle.over()
  H.spikes.over()
  H.block.over()
  C.over(arrested and "the arrest" or "the call is over")
  H.order.over(arrested and "in cuffs" or "the call is over")
  local who, cops, kind = call.suspect, officers, call.kind
  local result = n("ENTITY::IS_ENTITY_DEAD", who) == true and "dead" or arrested and "arrest" or call.away and "away" or call.broke and "broke" or "off"
  if call.question then vh.note_close(call.question) end
  if text or call.broke then H.inquiry.call(call, result); H.city.ended(call, result, officers) end      -- without a word it is a load or a cell
  if result == "arrest" or result == "dead" then      -- on the list already, or with a warrant: they sit, and somebody of the family comes
    U.remember(result == "dead" and "dead" or call.shot and (n("ENTITY::GET_ENTITY_HEALTH", who) or 0) < 0.7 * (n("ENTITY::GET_ENTITY_MAX_HEALTH", who, false) or 0) and "hurt" or "arrest", who, {name = kind.name, what = kind.text, fair = not (kind.scene and kind.scene.innocent), nature = kind.nature, kin = kind.no ~= nil or kind.warrant ~= nil})
  end
  officers = {}
  call = nil
  if not arrested then
    release(who)
    for _, o in ipairs(cops) do release(o) end
  elseif not (hold and hold(who, cops)) then handOver(who, cops) end
  schedule()
  if text then vh.notify(text) end
  if kind.no and (result == "arrest" or result == "dead") then H.known.caught(kind.no, result) end
  if kind.ended then kind.ended(result) else H.arc.told({what = kind, name = kind.name}, result) end        -- a call with a scene hears how it went
end
local function away(text)
  call.away = true
  H.known.lost(call, "away")
  escaped = escaped + 1
  vh.store.set("escaped", escaped)
  B.add(call.kind.text, "away")
  close(text)
end

local function pay(amount, what)
  local plain = math.min(5000, math.floor(amount * (1 + 0.1 * (rank() - 1)) * (call.backup and 0.75 or 1) * cfg.pay / 100))   -- backup takes a quarter
  amount = math.min(5000, S.wage(plain))           -- as Economy's money balance weighs it
  local before = rank()
  local ok, why = vh.cash_add(math.max(1, amount))
  if not ok then ok, why = vh.bank_add(math.max(1, amount)) end      -- a full wallet
  arrests = arrests + 1
  vh.store.set("arrests", arrests)
  if call.chase then chases = chases + 1; vh.store.set("chases", chases) end
  if ok then
    earned = earned + amount
    vh.store.set("earned", earned)
    vh.emit("income", {from = "police-duty", what = "an arrest", sum = math.max(1, amount), kind = "wage", t = S.minute()})
  end
  vh.emit("police_arrest", {})
  local facts = {what = call.kind.text, car = call.chase, armed = call.kind.armed ~= nil, pay = plain, used = call.kind.scene and (call.shot and "gun" or call.stunned and "stun" or call.ran and "run" or "words") or nil,
    late = call.kind.scene ~= nil, act = call.kind.act, ran = call.kind.scene == nil or call.ran, attacked = call.kind.began or call.kind.scene == nil and call.kind.armed ~= nil,
    clear = call.kind.clear, confessed = call.kind.confessed, proof = call.kind.proof, warrant = call.kind.warrant, name = call.kind.name, look = call.kind.look, nature = call.kind.nature, no = call.kind.no}
  facts.got = ok and math.max(1, amount) or 0      -- goes back when you let them go (asks.lua)
  H.asks.about(call.suspect, {kind = call.kind, facts = facts, rough = call.shot or call.stunned})
  local asks = not call.kind.quick and not (call.kind.scene and call.kind.scene.innocent) and not n("ENTITY::IS_ENTITY_DEAD", call.suspect)      -- a traffic stop and a dead suspect need no report
  local living, kind = not n("ENTITY::IS_ENTITY_DEAD", call.suspect), call.kind
  if living then S.deed("arrest", {points = 1, seen = "witness"}) end
  if living and kind.armed and not kind.quick then U.alive() end      -- half the pay for a dead one, and this on top for a living one
  local how = not living and "dead" or call.stunned and "stun" or H.order.how(call) or call.chase and "chase" or "arrest"
  local searches = false
  close(ok and string.format("Police duty: %s - $%d", what, amount) or ("Police duty: " .. what .. ", not paid - " .. tostring(why)), true, living and cfg.search and function(who, cops)
    H.crew.hand(who, cops)
    searches = Q.begin(who, kind, function(found, cut)      -- over, whatever came of it: only now somebody fetches them, and only now the report
      facts.found = found
      handOver(who, cops)
      if asks and not cut then U.report(facts) end
    end)
    if searches then arrest.cuffed(who) end      -- the handcuffs are seen at once
    return searches
  end)
  if rank() > before then vh.notify("Police duty: promoted to " .. RANKS[rank()] .. " - 10 % more pay") end
  B.add(kind.text, how, ok and amount or 0)
  if asks and not searches then U.report(facts) end
end

-- A gunman you were sent after fights: that is your work, no crime of yours. Police Supremacy hears it (event "duty_force"). Without anybody
-- else hurt by you the game's own stars for it go again, four times in twenty seconds at the most.
local cleared, forceAt = {}, -1e9
local function force(s, now, me)
  if not call.kind.armed then return end
  if now - forceAt > 2000 then forceAt = now; vh.emit("duty_force", {from = "police-duty", ped = tostring(s)}) end
  local level = n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0
  if level == 0 or level > 3 or call.foul then return end
  for _, p in ipairs(vh.nearby_people(60, 32)) do
    if p ~= s and p ~= me and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, me, true, true) then
      call.foul = true
      return vh.log("police-duty: somebody else was hurt, the stars stay")
    end
  end
  for i = #cleared, 1, -1 do if now - cleared[i] > 20000 then table.remove(cleared, i) end end
  if #cleared >= 4 then return end
  cleared[#cleared + 1] = now
  n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me)
  vh.log("police-duty: " .. level .. " star(s) for the fight with the suspect, gone again")
end
local function flee(s, me, text)                  -- text: what you read; somebody armed fights, whatever they were about to do
  if text then vh.notify("Police duty: " .. (call.kind.armed and "they are armed, and they fight" or text)) end
  if call.kind.armed then n("TASK::TASK_COMBAT_PED", s, me, 0, 0, 0, 0) else n("TASK::TASK_FLEE_PED", s, me, 0, 0) end
  n("PED::SET_PED_KEEP_TASK", s, true)
end
local function noOne() schedule(); vh.notify("Police duty: no suspect could be placed - is SETTINGS > Labs > experimental spawning ON?") end
local function begin(kind, suspect, car, text)
  n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", suspect, true, true)
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", suspect, true)
  call = {suspect = suspect, car = car, chase = car ~= nil, kind = kind, started = vh.ticks(), covered = 0, state = car and "driving" or "running"}
  Q.over("the next call")
  call.mark = vh.marker_add_for(car or suspect, "objective")
  if call.mark then vh.marker_colour(call.mark, "red"); vh.marker_name(call.mark, "Suspect") end
  if kind.armed then vh.give_weapon(suspect, kind.armed) end
  if text then vh.notify("Dispatch: " .. kind.text .. ", " .. text .. " - marked on the map") end
end
local function chase(me, key)
  local p = posOf(me)
  local a = math.random() * 2 * math.pi
  local at, r, full
  for i = 0, 3 do                                -- a free piece of a lane; else another road, and without any a suspect on foot
    local b = a + i * math.pi / 2
    local q, h = vh.road_near({x = p.x + math.cos(b) * cfg.near * 1.5, y = p.y + math.sin(b) * cfg.near * 1.5, z = p.z})
    if q and math.abs(q.z - p.z) <= 25 then
      local free, way, _, taken = F.near(q, math.rad(h or 0), 0, 40)
      if free then at, r = free, way break end
      full = taken
    end
  end
  if not at then
    if full then vh.log("police-duty: no car chase, " .. full) end
    return false
  end
  local kind = CHASE[math.random(#CHASE)]
  local model = vh.find_model(kind.car)
  local car = model and vh.spawn_vehicle(model, {x = at.x, y = at.y, z = at.z + 0.5}, r)
  if not car then return false end
  local who = vh.spawn_ped(key, {x = at.x, y = at.y, z = at.z + 1.5}, r)
  if not who then vh.delete(car); return false end
  n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", car, true, true)
  n("PED::SET_PED_INTO_VEHICLE", who, car, -1)
  n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, true, true, false)
  n("PED::SET_DRIVER_ABILITY", who, 0.9)
  n("PED::SET_DRIVER_AGGRESSIVENESS", who, 0.8)
  begin(kind, who, car, distText(dist(p, at)) .. " away")
  n("TASK::TASK_VEHICLE_DRIVE_WANDER", who, car, 30.0, DRIVES.rush, false)
  n("PED::SET_PED_KEEP_TASK", who, true)
  return true
end
local function dispatch()
  if U.room.here() then return vh.notify("Police duty: not in the station") end
  if T.busy() then return vh.notify("Police duty: bring your prisoner to the station first") end
  if H.inquiry.off() then return vh.notify("Police duty: " .. H.inquiry.off()) end
  if call or U.case or U.stop or X.on() or H.city.on() then return vh.notify("Police duty: finish the current call first") end
  local me = myPed()
  if not me or n("ENTITY::IS_ENTITY_DEAD", me) then return end
  local look = MODELS[math.random(#MODELS)]
  local key = vh.find_model(look)
  if not key then return noOne() end
  if inCar(me) and math.random(100) <= cfg.chases and chase(me, key) then call.look, call.turn = look, H.twist.roll(call.kind, true) return end
  local kind = H.twist.kind(math.random(100) <= cfg.armed and ARMED or UNARMED)
  local turn = H.twist.roll(kind)
  if turn then local own = {} for k, v in pairs(kind) do own[k] = v end kind = own end      -- a turn may change what they have on them
  local p = posOf(me)
  local a = math.random() * 2 * math.pi
  local r = cfg.near * (0.8 + math.random() * 0.4)
  local at = {x = p.x + math.cos(a) * r, y = p.y + math.sin(a) * r, z = p.z + 2.0}
  local spot = U.spot(cfg.near, cfg.near * 0.6, cfg.near * 1.4)      -- beside a road, on the ground and not before your eyes; without a road the old way
  if spot then at, r = {x = spot.x, y = spot.y, z = spot.z + 0.5}, S.far(spot, p) end
  if spot and (turn == "gone" or turn == "alarm") and H.twist.empty(kind, turn, spot, distText(r) .. " from you") then return schedule() end
  local suspect = vh.spawn_ped(key, at, a)
  if not suspect then return noOne() end
  n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", suspect, true)
  begin(kind, suspect, nil, distText(r) .. " from you")
  call.look, call.turn = look, turn
  flee(suspect, me)
end

-- The radio: somebody marked who runs, or a witness who waits for you (scene.lua). Without a place for that one the first.
local function radio()
  if not cfg.scene or H.inquiry.off() or call or U.case or U.stop or X.on() or H.city.on() or T.busy() or U.room.here() then return dispatch() end
  local function begin(o) vh.after(0, function() if not X.begin(o) and not call and not U.case and not U.stop and not X.on() then dispatch() end end) end
  if H.arc.two(function(what) begin({what = what}) end) then return schedule() end
  if math.random(100) > 55 then return dispatch() end
  schedule()
  local what = H.arc.what()
  if cfg.truth and not what and math.random(100) <= 45 then      -- two people, and each tells it their way
    return vh.after(0, function() if not H.truth.begin() then begin({before = H.known.again(35)}) end end)
  end
  begin({before = H.known.again(35), what = what})
end

-- What duty.lua asks and does through this file.
H = {n = n, drives = DRIVES, free = F, cfg = setmetatable({}, {__index = function(_, k) return cfg[k] end}), rank = rank, ranks = RANKS, schedule = schedule, medics = medics}
function H.call() return call end
H.flee = flee
function H.up(s, me, now, text)                   -- they give up: hands up, and the cuffs come next
  n("TASK::CLEAR_PED_TASKS", s, true, false)
  n("TASK::TASK_HANDS_UP", s, -1, me, -1, 0)
  call.state, call.covered, call.gaveUp, call.standsTill, call.turn = "hands up", now, now, nil, nil
  vh.notify("Police duty: " .. text)
end
function H.bringing() return T.busy() end
function H.close(text) if call then close(text) end end
function H.onDuty() return onDuty end
function H.arrests() return arrests end
function H.earn(sum) earned = earned + sum; vh.store.set("earned", earned) end
local dutyRow, page
function H.duty(on)
  onDuty = on
  vh.store.set("on_duty", on and not (U and U.shift()))      -- a shift is only in memory: after the game has ended you are not on duty without one
  if not on then Z.back("off duty") end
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
function H.chase(who, car, kind)                   -- somebody of a traffic stop drives away: the car chase, as every other one
  vh.adopt(car)
  begin(kind, who, car)
  n("PED::SET_DRIVER_AGGRESSIVENESS", who, 0.8)
  n("TASK::TASK_VEHICLE_DRIVE_WANDER", who, car, 30.0, DRIVES.rush, false)
  n("PED::SET_PED_KEEP_TASK", who, true)
  vh.notify("Police duty: they drive away! After them")
end
function H.hunt(who, kind, up, mate)               -- somebody of a call with a scene: up: their hands are up already; mate: the officer who came with you
  begin(kind, who)
  if mate then H.crew.drop(mate) call.backup = true; officers[#officers + 1] = mate; n("TASK::TASK_ARREST_PED", mate, who) end
  if not up then call.ran = true return flee(who, myPed(), "they run. After them") end
  call.state, call.covered, call.gaveUp = "hands up", vh.ticks(), vh.ticks()
  n("TASK::CLEAR_PED_TASKS", who, true, false)
  n("TASK::TASK_HANDS_UP", who, -1, myPed(), -1, 0)
  vh.notify("Police duty: hands up! Walk up to cuff them")
end
local function log(text, ...) vh.log("police-duty: " .. string.format(text, ...)) end
local function standing(by) U.standing(by) end
B = load(vh.read_file("book.lua"), "=book")()(vh, S, {log = log, arrests = function() return arrests end, chases = function() return chases end, standing = standing})
Q = load(vh.read_file("search.lua"), "=search")()(vh, {n = n, log = log, say = function(text) vh.notify("Police duty: " .. text) end, standing = standing}, S)
H.book, H.things = B, Q.THINGS
-- A mistake with the stun gun: the duty book, your standing and the shift hear of it. One for each suspect.
local function misuse(text)
  B.add(text, "mistake", 0)
  U.wrong()
  vh.notify("Police duty: " .. text .. ". That is noted against you")
end
Z = load(vh.read_file("stun.lua"), "=stun")()(vh, {n = n, log = log, wrong = misuse, onDuty = function() return onDuty and cfg.stun end}, S)
H.stun = Z
-- Hit by the stun gun: they lie there and are cuffed at once. true: this look at the call is over.
local GRACE, HELD, CUFFED = 1200, 1200, 1500      -- ms: they had only just given up; ms after the last sign of it; ms in which the cuffs have to hold
local function stunned(s, d, now, me)
  local c = call
  if cfg.stun and Z.hit(s) then
    if not c.stunAt and not c.misused then
      if c.state == "hands up" and (c.stunned or now - (c.gaveUp or c.covered) > GRACE) then c.misused = true; misuse("the stun gun on somebody who had given up")
      elseif not c.kind.armed then c.misused = true; misuse("the stun gun on somebody who was not armed") end
    end
    if not c.stunned then log("the suspect is stunned, %.0f m away", d); vh.notify("Police duty: stunned. Walk up and cuff them") end
    c.stunned, c.stunAt = true, now
    if c.state ~= "stunned" then c.state = "stunned" end
  end
  if c.state ~= "stunned" then return false end
  if c.cuffing then
    if n("TASK::IS_PED_CUFFED", s) == true then pay(c.kind.pay, "suspect stunned and arrested") return true end
    if now - c.cuffing > CUFFED then            -- the game does not cuff somebody who lies there: as always then
      log("the cuffs do not hold on somebody who is stunned")
      c.cuffing, c.noCuffs = nil, true
    end
    return true
  end
  if d < 2.5 and not c.noCuffs and n("PED::IS_PED_ON_FOOT", me) then c.cuffing = now; n("TASK::CUFF_PED", s) return true end
  if now - c.stunAt > HELD then                  -- they come to: hands up
    c.stunAt, c.state, c.covered = nil, "hands up", now
    n("TASK::CLEAR_PED_TASKS", s, true, false)
    n("TASK::TASK_HANDS_UP", s, -1, me, -1, 0)
  end
  return true
end
H.paid = pay
H.isOfficer = load(vh.read_file("police.lua"), "=police")()(vh)      -- by the model and by the group COP
H.tackle = load(vh.read_file("tackle.lua"), "=tackle")()(vh, H, S)
H.spikes = load(vh.read_file("spikes.lua"), "=spikes")()(vh, H, S)
H.block = load(vh.read_file("block.lua"), "=block")()(vh, H, S)
H.k9 = load(vh.read_file("k9.lua"), "=k9")()(vh, {call = H.call, stop = function() return U and U.stop end, search = function() return Q.waits() end, say = function(text) vh.notify("Police duty: " .. text) end, log = log}, S)
H.nature = load(vh.read_file("nature.lua"), "=nature")()()
U = load(vh.read_file("duty.lua"), "=duty")()(vh, H, S)
X = load(vh.read_file("scene.lua"), "=scene")()(vh, H, S, U, H.nature)
H.scene = X
H.truth = load(vh.read_file("truth.lua"), "=truth")()(vh, H, S, U, X, load(vh.read_file("stories.lua"), "=stories")()())
H.radio = radio
H.distance = distText
H.twist = load(vh.read_file("twist.lua"), "=twist")()(vh, H, S, U)
H.dispatch = dispatch
H.order = load(vh.read_file("order.lua"), "=order")()(vh, H, S, U)
H.front = load(vh.read_file("front.lua"), "=front")()(vh, H, S, U)
H.radar = load(vh.read_file("radar.lua"), "=radar")()(vh, H, S, U)
H.lookout = load(vh.read_file("lookout.lua"), "=lookout")()(vh, H, S, U)
H.check = load(vh.read_file("check.lua"), "=check")()(vh, H, S, U)
H.city = load(vh.read_file("city.lua"), "=city")()(vh, H, S, U)
H.arc = load(vh.read_file("arc.lua"), "=arc")()(vh, H, S, U)
H.inquiry = load(vh.read_file("inquiry.lua"), "=inquiry")()(vh, H, S, U)
H.known = load(vh.read_file("known.lua"), "=known")()(vh, H, S, U)
T = load(vh.read_file("bring.lua"), "=bring")()(vh, {n = n, cfg = H.cfg, log = log, say = function(text) vh.notify("Police duty: " .. text) end, station = function(p) return U.nearest(p) end, release = release,
  letGo = function(who) return H.asks.letGo(who) end,
  judged = function(good, sum, text, who)         -- somebody who did nothing: the way is paid, but it is no good deed (scene.lua says the rest)
    if who and H.asks.wrong(who) then return U.reward(sum, text) end
    return U.judged(good, sum, text)
  end, standing = standing, distance = distText,
  away = function(text) escaped = escaped + 1; vh.store.set("escaped", escaped); vh.notify("Police duty: " .. text) end}, S, arrest)
H.release, H.unit = release, function() return C.unit() end
function H.officers() return officers end
function H.searching() return Q.busy() end
H.crew = load(vh.read_file("crew.lua"), "=crew")()(vh, H, S, U, arrest)
H.asks = load(vh.read_file("asks.lua"), "=asks")()(vh, H, S, U, arrest, T)

local function onFoot()                           -- two officers near the suspect; -> how many came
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
  return #officers
end
C = load(vh.read_file("car.lua"), "=car")()(vh, {n = n, log = log, drives = DRIVES,
  out = function(list)                            -- they stand beside their car: from here on as those who come on foot
    if not call then for _, o in ipairs(list) do release(o) end return end
    for _, o in ipairs(list) do
      n("TASK::TASK_ARREST_PED", o, call.suspect)
      officers[#officers + 1] = o
    end
    vh.notify("Police duty: the patrol car is here")
  end,
  foot = function(why)
    log("the patrol car does not come: %s", why)
    if not call or not alive(call.suspect) then return end
    if onFoot() == 0 then call.backup = nil; return vh.notify("Police duty: nobody is free right now") end
    vh.notify("Police duty: the patrol car does not get through. Two officers come on foot")
  end}, S, F)
H.patrols = C.patrols
local function backup()
  if X.on() then return vh.after(0, function() if X.on() then X.backup() end end) end
  if not call then return vh.notify("Police duty: no call") end
  if call.backup then return vh.notify("Police duty: backup is already on its way") end
  if not alive(call.suspect) then return end
  if cfg.car then
    call.backup = true
    C.send(call.suspect)
    return vh.notify("Police duty: a patrol car is on its way (a quarter less pay)")
  end
  if onFoot() == 0 then return vh.notify("Police duty: nobody is free right now") end
  call.backup = true
  vh.notify("Police duty: two officers are with you (a quarter less pay)")
end

-- The car chase: they drive until you box them in, they crash or the car gives up; then they get out and run.
local function follow(s, me, d, now)
  if not n("ENTITY::DOES_ENTITY_EXIST", call.car) or not inCar(s) then
    H.spikes.over("they are out of the car")
    H.block.over("they are out of the car")
    H.city.crash(call)
    call.state, call.started = "running", now
    if call.mark then vh.marker_remove(call.mark) end
    call.mark = vh.marker_add_for(s, "objective")
    if call.mark then vh.marker_colour(call.mark, "red") end
    if H.order.out(call, s, me, now) or H.twist.out(call, s, me, now) then return end
    return flee(s, me, "they are out of the car and run - after them")
  end
  if d > 400 then return away("Police duty: the car got away") end
  if now - call.started > 420000 then return away("Police duty: the call timed out") end
  H.spikes.tick(call, s, me, d, now)
  H.block.tick(call, s, me, d, now)
  local slow = n("ENTITY::GET_ENTITY_SPEED", call.car) < 2.5
  if slow and d < 28 then call.stuck = (call.stuck or 0) + 1 else call.stuck = 0 end
  if H.order.holds(call, s, me, d, now) then return end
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
  if onDuty and cfg.stun and me then Z.tick(call and call.suspect) end
  if not call then
    if onDuty and nextCall > 0 and now >= nextCall and me and not U.tired() and not U.case and not U.stop and not X.on() and not H.inquiry.here() and not H.city.on() and not T.busy() and not U.room.here() and vh.mission() ~= true and n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) == 0 then
      if cfg.calm > 0 and math.random(100) <= cfg.calm then
        schedule()
        vh.after(0, function() if not U.calm() and not call and not U.case and not U.stop and not X.on() then dispatch() end end)      -- nobody could be placed: a suspect instead
      else radio() end
    end
    return
  end
  if not me or n("ENTITY::IS_ENTITY_DEAD", me) then return close("Police duty: you are down - the call goes to another unit") end
  if vh.mission() == true then return close("Police duty: you have something else to do, the call goes to another unit") end
  local s = call.suspect
  if not n("ENTITY::DOES_ENTITY_EXIST", s) then return close("Police duty: the suspect is gone") end
  force(s, now, me)
  if not call.shot and n("PED::IS_PED_SHOOTING", me) == true and not Z.inHand() then call.shot = true end
  if n("ENTITY::IS_ENTITY_DEAD", s) then
    if call.kind.armed then return pay(math.floor(call.kind.pay / 2), "armed suspect stopped (dead)") end
    return close("Police duty: the suspect died - no pay for an unarmed one")
  end
  local d = dist(posOf(me), posOf(s))
  if d < 20 then call.near = true end
  H.known.watch(call, now, me)
  if not call then return end
  if call.state == "driving" then return follow(s, me, d, now) end
  if H.tackle.tick(call, s, me, d, now) then return end      -- they lie on the ground: nobody gives up and nobody gets away meanwhile
  if d > 250 then return away("Police duty: the suspect got away") end
  if now - call.started > 240000 then return away("Police duty: the call timed out") end
  if stunned(s, d, now, me) then return end
  if n("TASK::IS_PED_CUFFED", s) == true then return pay(call.kind.pay, #officers > 0 and "your backup has them" or "suspect arrested") end      -- an officer was quicker
  local mate
  for _, o in ipairs(officers) do if alive(o) and not inCar(o) then mate = math.min(mate or 1e9, dist(posOf(o), posOf(s))) end end
  local aiming = n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", n("PLAYER::GET_PLAYER_INDEX"), s)
  if aiming and call.kind.armed and call.state == "running" and Z.inHand() then aiming = false end      -- nobody with a gun gives up before a stun gun: hit them
  if call.state == "running" and H.twist.tick(call, s, me, d, now) then return end
  if call.state == "running" then
    if (aiming and d < 25) or (d < 3 and n("PED::IS_PED_ON_FOOT", me) and not H.tackle.wants(now)) or mate and mate < 3 and not call.kind.armed or call.dogHas or U.dog(d, call, now) then
      H.up(s, me, now, "hands up! Keep them covered and walk up to cuff them")
    end
  elseif call.state == "hands up" then
    if H.order.tick(call, s, me, d, now) then return end
    if mate and mate < 2.5 and now - call.covered > 2500 then      -- your backup stands beside them: they cuff them, wherever you are
      n("TASK::CUFF_PED", s)
      return pay(call.kind.pay, "your backup has them")
    end
    if d > 30 and not (mate and mate < 10) then
      call.state = "running"
      return flee(s, me, "you let them go too far - they run again")
    end
    if d < 2.5 and n("PED::IS_PED_ON_FOOT", me) and now - call.covered > 1500 then
      n("TASK::CUFF_PED", s)
      return pay(call.kind.pay, "suspect arrested")
    end
  end
end)
local function halt(why)                          -- a load, or the mod stops: everything goes back at once. arrest.stop() comes after it: it gets those of a search
  H.twist.over(why)
  H.order.over(why)
  H.front.reset()
  H.lookout.over(why)
  H.crew.over(why)
  H.asks.halt(why)
  if call then close() end
  Q.over(why, true)
  T.over(why, "cut")
  U.halt()
end
local hurt, reloaded = false, false              -- you died; and since then the menu has told of a load
vh.on("player_died", function() hurt, reloaded = true, false end)
vh.on("save_loaded", function() reloaded = true end)
vh.on("player_spawned", function(_, v)            -- why: "load", "death" or "switch". A menu that does not say it: a death is what came after "player_died"
  local mine, fell, why = U.shift(), hurt, type(v) == "table" and v.why or nil
  if why then fell = why == "death" end
  hurt = false
  Z.forget()
  halt("a load")
  arrest.stop("the game was loaded")
  ride.stop("a load")
  cares = {}
  if not mine then return end                     -- a shift does not end without a word, with the radio calling on
  H.duty(false)
  vh.after(5000, function()
    if not why and reloaded then fell = false end      -- you died and loaded a save: for that the menu has no "why". The minutes of the shift are gone with that game
    U.ended(mine, fell, why == "switch")
  end)
end)
vh.on("custody", function(_, v)                   -- in a cell nobody is on duty
  if type(v) ~= "table" or v.on ~= true then return end
  if call then close() end
  H.twist.over("a cell")
  H.crew.over("a cell")
  H.asks.halt("a cell")
  Q.over("a cell", true)
  T.over("a cell", "patrol")
  U.halt()
  if onDuty then H.duty(false); vh.notify("Police duty: they have you, so you are off duty") end
end)
-- "job_on": the others hear that you work, so nobody drops in on you and no second job begins. Looked at once a second, because duty goes
-- on and off in five places. Said again every 20 minutes (stage.lua forgets a job after an hour) and after a load (it forgets every job then).
local told = {on = false, at = 0, again = 1200000}      -- one table: this file is near the 200 names a Lua function may have
function told.look(now)
  if onDuty == told.on and (not onDuty or now - told.at < told.again) then return end
  told.on, told.at = onDuty, now
  vh.emit("job_on", {from = "police-duty", id = "duty", on = onDuty})
end
vh.every(1000, function() told.look(vh.ticks()) end)
vh.on("player_spawned", function() told.on = false end)
function told.ended(why)                          -- the mod ends. "load", "undo", "fresh": another save is there already, and it says what is in your hand
  if told.on then told.on = false; vh.emit("job_on", {from = "police-duty", id = "duty", on = false}) end
  H.city.role(false)
  if why == "load" or why == "undo" or why == "fresh" then Z.forget() else Z.back("the mod stops") end
  U.room.stop(); halt("the mod stops"); arrest.stop(); ride.stop("the mod stops"); U.save()
end
vh.on_stop(function(why) told.ended(why) end)
vh.every(1000, function() U.tick(vh.ticks()) H.twist.look(vh.ticks()) H.crew.tick(vh.ticks()) H.front.tick(vh.ticks()) H.order.look() if not vh.paused() then H.lookout.tick(vh.ticks()) end end)
vh.every(3000, function() H.city.role(onDuty) if onDuty then vh.emit("duty_badge", {from = "police-duty"}) end end)      -- your uniform is a real one now: Police Supremacy
vh.every(3000, function() if call or T.busy() then vh.emit("guns_free", {from = "police-duty"}) end end)      -- on a call an officer needs no gun permit

local function giveUp()
  if U.case then U.over("handed back"); return vh.notify("Police duty: call handed back") end
  if T.busy() then T.over("handed back", "patrol"); return vh.notify("Police duty: a patrol car fetches your prisoner") end
  if U.stop then U.stopOver("handed back"); return vh.notify("Police duty: they drive on") end
  if H.city.on() then H.city.over("handed back", true); return vh.notify("Police duty: call handed back") end
  if X.on() then X.over("handed back"); return vh.notify("Police duty: call handed back") end
  if not call then return vh.notify("Police duty: no call") end
  close("Police duty: call handed back")
end
function H.way()                                   -- to the nearest station
  local p = myPed()
  local at = p and U.nearest(posOf(p))
  if at then vh.emit("guide_to", {name = at.name, x = at.x, y = at.y, z = at.z, from = "police-duty"}) end
end
function H.calm() vh.after(0, function() if not U.calm() then vh.notify("Police duty: no calm call right now") end end) end
function H.witness() vh.after(0, function() if not X.begin() then vh.notify("Police duty: no call with a witness right now") end end) end
function H.sides() vh.after(0, function() if not H.truth.begin() then vh.notify("Police duty: no call with two sides right now") end end) end
function H.words()                                 -- what the duty desk says about now
  local out = {{text = "Call", sub = H.says.call()}}
  if call then
    out[2] = {text = "Suspect", right = H.says.suspect()}
    local b = H.says.backup()
    out[3] = {text = "Backup", right = b == "none" and "not called" or b}
  end
  out[#out + 1] = {text = "Last arrest", right = H.says.last()}
  out[#out + 1] = {kind = "bar", text = "Standing", right = U.my.standing .. " of 100", value = U.my.standing / 100, tone = U.my.standing < 30 and "warn" or nil}
  return out
end
function H.sums()                                  -- since your first day
  return {{text = "Rank", sub = H.says.rank()}, {text = "Arrests", sub = H.says.arrests()}, {text = "Got away", right = tostring(escaped)}, {text = "Earned", right = "$" .. earned}}
end
function H.rows()                                  -- and what can be done now: text, what about it, why not, what it calls
  if call or X.on() then
    return {{"Send backup (two officers)", "A quarter less pay.", call and call.backup and "backup is already on its way" or nil, backup},
      {"Spike strip ahead", "Once in a chase", (function() local why = H.spikes.why(call, vh.ticks()) return why and vh.translate(why) end)(), function() H.spikes.begin() end},
      {"Half a roadblock ahead", "Once in a chase", (function() local why = H.block.why(call, vh.ticks()) return why and vh.translate(why) end)(), function() H.block.begin() end},
      {"Another unit takes this call", "A third of the pay.", not call and "Not this one" or U.why(6), U.delegate}, {"Give up this call", nil, nil, giveUp, confirm = "Give up this call?"}}
  end
  local busy = H.inquiry.off() or not U.free() and "You have something to do already" or nil
  return {{"Call me now", nil, busy, radio}, {"Check vehicle", "Look at a car, no more than 40 m away", (function() local why = H.check.why() return why and vh.translate(why) end)(), function() H.check.begin() end}, {"Order a tow truck", "Broken cars in the road around you", nil, function() U.orderTow() end}, {"A call with a witness now", "Ask, look for them, and talk first", busy, H.witness}, {"A calm call now", "Listen first, then decide", busy, H.calm},
    {"Take over a case", "One a day", U.why(3) or U.my.caseDay == S.day() and "one case a day. Tomorrow there is another" or nil, function() U.investigate() end}}
end
H.desk = load(vh.read_file("desk.lua"), "=desk")()(vh, H, U)
page = vh.page("Police duty")
page:action("The duty desk", H.desk.open)
page:help("Everything of this page about your calls, your shift, your duty book and who got away, on one window.")
page:section("Status")
H.says = {}                                         -- the same words for the page of the mod and for the window (desk.lua)
function H.says.call()
  if call then return call.fall and "On the ground: get to them" or ({driving = "Car chase", running = "Suspect on the run", ["hands up"] = "Cuff them", stunned = "Stunned: cuff them now"})[call.state] or "-" end
  if X.on() then return X.text() end
  if H.city.on() then return H.city.text() end
  if U.case then return "A calm call: look for the marker" end
  if U.stop then return U.stop.state == "moving" and "Traffic stop: they drive to another place" or U.stop.state == "stopping" and "Traffic stop: they pull over" or "Traffic stop: walk to the window" end
  if T.busy() then return T.word() end
  if not onDuty then return "Off duty" end
  return string.format("Next one in about %d s", math.max(0, (nextCall - vh.ticks()) // 1000))
end
function H.says.suspect() return call and alive(call.suspect) and (distText(dist(posOf(myPed()), posOf(call.suspect))) .. " away") or "-" end
function H.says.backup()
  local u = C.unit()
  if u and u.state ~= "there" then return u.far and string.format("on its way, %s to go", distText(u.far)) or "on its way" end
  return #officers > 0 and "with you" or "none"
end
function H.says.last() return Q.busy() and "waits to be searched" or arrest.text() end
function H.says.rank() return RANKS[rank()] .. (rank() < #RANKS and string.format(" (%d to the next)", 10 - arrests % 10) or "") end
function H.says.arrests() return string.format("%d, %d after a car chase", arrests, chases) end
page:status("Call", H.says.call)
page:status("Suspect", H.says.suspect)
page:status("Backup", H.says.backup)
page:status("Last arrest", H.says.last)
page:help("With Better Life > City services a patrol car fetches them. Otherwise your backup leads them away on foot, or they are gone once you are away. In testing.")
page:status("Rank", H.says.rank)
page:status("Arrests", H.says.arrests)
page:status("Got away", function() return escaped end)
page:status("Earned", function() return "$" .. earned end)
page:status("Standing", function() return U.my.standing .. " of 100" end)
page:help("Right decisions lift it, mistakes cost. Under 30, or with something open, a conviction or probation in your own record, the tasks of the higher ranks stay closed.")
page:section("Duty")
onDuty = vh.store.get("on_duty", false)
dutyRow = page:toggle("On duty", onDuty, function(x)
  if x and H.inquiry.off() then page:set(dutyRow, false) return vh.notify("Police duty: " .. H.inquiry.off()) end
  if x and S.working() then page:set(dutyRow, false) return vh.notify("Police duty: first finish the job you are doing") end
  if x and U.drunk() then page:set(dutyRow, false) return vh.notify("Police duty: you have been drinking. Sober up first") end
  onDuty = x
  vh.store.set("on_duty", x)
  if x then schedule(); vh.notify("Police duty: on duty - wait for the radio")
  else nextCall = 0; Z.back("off duty"); vh.notify("Police duty: off duty") end
end)
page:no_profile()                                  -- a profile saved on duty must not start the duty
page:help("The radio calls you by itself. Not while the police are after you.")
page:action("Call me now", radio)
page:action("Send backup (two officers)", backup)
page:help("Two officers come to the suspect and arrest them with you. A quarter less pay.")
page:action("Order a tow truck", function() U.orderTow() end)
page:help("In testing. Broken cars that stand in the road within 45 m of you are towed, two by truck and the others when nobody looks. Needs City services. It costs nothing.")
page:action("Spike strip ahead", function() H.spikes.begin() end)
page:help("In testing. In a car chase, after a minute of it and once in each. It lies on the road ahead of them for a moment only. Whoever drives over it has a flat tyre, you as well.")
page:action("Half a roadblock ahead", function() H.block.begin() end)
page:help("In testing. In a car chase, once in each: a patrol car and six cones close half of the road ahead of them. The other half stays open for everybody. They brake, swerve past it or give up.")
page:action("Give up this call", giveUp)
page:action("Stun gun: take or put away", Z.switch)
page:help("In testing. On duty only. Whoever it hits can be cuffed at once. An armed suspect does not give up before it, you have to hit them. On somebody who has given up or is not armed it is noted against you.")
page:action("A call with a witness now", H.witness)
page:help("In testing. Ask the witness what they look like and where they went. Then look for them among the people there: a key beside whoever stands near you. Words come before force, and some of them did nothing.")
page:action("A call with two sides now", H.sides)
page:help("In testing. Two people, and one of them may lie. Hear both, look at the place, tell them what does not fit, then decide about each of them.")
page:action("A calm call now", H.calm)
page:help("Two people who quarrel, a shoplifter, somebody missing, a car on the wrong spot, somebody who needs help. Listen first, then decide.")
page:section("A shift")
page:status("Shift", function()
  local x = U.shift()
  return x and string.format("%d of 15 min, %d well done, %d mistakes", math.min(15, (vh.ticks() - x.since) // 60000), x.good, x.bad) or "none"
end)
page:action("Way to the nearest station", H.way)
page:action("End the shift here", function() if U.shift() then U.finish() else vh.notify("Police duty: you are not on a shift") end end)
page:help("A shift begins and ends at one of 20 police stations and lasts 15 real minutes. It pays by the minute, on top of the calls.")
page:section("What a rank opens")
page:action("Stop the car ahead", function() U.flash() end)
page:action("Check vehicle", function() H.check.begin() end)
page:help("In testing. On duty, look at a car no more than 40 m away. The radio says its model, its colour, what its plate looks like, and whether something is on file. A wanted car only matches the description: be sure after the stop.")
page:action("Speed radar: hold or clear", function() H.radar.key() end)
page:action("Stop the car you measured", function() H.radar.stop() end)
page:action("What does the radio look for", function() H.lookout.now() end)
page:help("In testing. On duty and at the wheel, a line shows how fast the car ahead is and what is allowed there. Too fast: the value is held, and at the window it is your reason.")
page:action("Send the stopped car to another place", function() U.move.ask() end)
page:help("From Senior officer on. Drive up behind somebody, press this, walk to the window and read the papers. A mistake costs standing.")
page:action("Take over a case", function() U.investigate() end)
page:help("From Corporal on, one a day. The mod Cases has it.")
page:info("From Sergeant on your dog holds somebody who runs, when Pet dog is with you.")
page:action("My checkpoint: build or take away", function() vh.after(0, U.checkpoint) end)
page:help("From Lieutenant on. In testing, and off below.")
page:action("Another unit takes this call", function() U.delegate() end)
page:help("As Captain. A third of the pay.")
page:section("Who got away")
for i = 1, 4 do page:status("Wanted " .. i, function() return H.known.line(i) end) end
page:help("In testing. 1 is the latest one. They turn up in calls again, or somebody has seen them.")
page:action("Way to somebody who got away", function() H.known.lead() end)
page:help("When somebody has seen them. Walk up without running, siren or gun, and it may go quietly.")
page:section("Duty book")
page:status("Awards", B.awards)
page:help("Ten arrests, five car chases, ten calm calls decided right, five perfect reports, a shift with five stars, fifty arrests. Each lifts your standing by 3.")
for i = 1, 5 do page:status("Case " .. i, function() return B.line(i) end) end
page:help("Case 1 is the latest one. The book keeps twenty.")
page:action("Write my duty book into a file", function() vh.notify(B.write()) end)
page:help("As duty-book.txt, in the folder of the mod.")
cfg = page:settings({
  {id = "every", label = "A call about every", section = "Settings", min = 0.5, max = 10, step = 0.5, default = 2, unit = "min"},
  {id = "armed", label = "Armed suspects", min = 0, max = 100, step = 10, default = 50, unit = "%", help = "They shoot or stab instead of running."},
  {id = "chases", label = "Car chases", min = 0, max = 100, step = 10, default = 30, unit = "%", help = "Only while you sit in a vehicle yourself. Box the car in or make it crash: then they get out and run."},
  {id = "near", label = "Distance of a call", min = 30, max = 150, step = 10, default = 60, unit = "m"},
  {id = "pay", label = "Pay", min = 25, max = 300, step = 25, default = 100, unit = "%", help = "100 % is $300 to $1,300 an arrest, 10 % more for each rank."},
  {id = "calm", label = "Calm calls", min = 0, max = 100, step = 10, default = 40, unit = "%", help = "How many of the radio's calls are no hunt."},
  {id = "scene", label = "Calls with a witness", default = true, help = "In testing. About every second call has no red marker, but somebody who tells you what they saw. Off: every suspect is marked, as before."},
  {id = "truth", label = "Calls with two sides", default = true, help = "In testing. Two people tell what happened, and one of them may lie. Traces at the place and the radio help. The case stays open until you have decided about both, and at the end you hear how it really was."},
  {id = "known", label = "Who got away stays on a list", default = true, help = "In testing. You meet them again in a later call, or where somebody has seen them."},
  {id = "breakoff", label = "The radio may break off a chase", default = true, help = "In testing. When somebody else gets hurt, the radio asks once. Breaking it off is right when they know who it is. Going on costs standing for everybody who gets hurt after that."},
  {id = "inquiry", label = "An inquiry after a shot", default = true, help = "In testing. Somebody hurt or killed by you: an officer from inside asks three questions, and the facts are known. Justified: nothing follows. Else the shift is over, and for the worst you are off duty for some days."},
  {id = "arc", label = "A shift with a beginning and an end", default = true, help = "In testing. A word at the desk and one person to look for, sometimes two calls at once, a last call, and at the end what became of them."},
  {id = "city", label = "Incidents with the other services", default = true, help = "In testing, with Better Life > City services. On duty you are the police of an accident, a fire or a fight in the city: close the road, hear the witnesses, write down the cause. A chase that ends badly calls the others."},
  {id = "steps", label = "Traffic stops in steps", default = true, help = "In testing. Questions, out of the car, a search, a sobriety test, in the order you like. You can still decide at once, with less to go on. Off: the papers and a decision, as before."},
  {id = "steps_flee", label = "Drivers may flee", default = true, help = "Whoever has something to lose sometimes drives off or runs. The others stay. Off: nobody does."},
  {id = "twists", label = "Calls that turn out differently", default = true, help = "In testing. Most go as ever. Now and then somebody gives up at once, runs after all, throws something away, or is too tired after a chase."},
  {id = "twists_empty", label = "Nobody there, or a mistake", default = true, help = "Some calls are over when you arrive. They are paid like a short patrol."},
  {id = "twists_armed", label = "An unexpected knife", default = true, help = "Rare, with a warning first. Never when Armed suspects is at 0 %."},
  {id = "radar", label = "The speed radar", default = true, help = "In testing. The line with the speed of the car ahead, on duty and at the wheel."},
  {id = "radar_over", label = "Too fast from", min = 5, max = 40, step = 5, default = 15, unit = "%", help = "So much over the limit counts. Below it the radar says nothing."},
  {id = "lookout", label = "Cars that fit a description", default = true, help = "In testing. Now and then on patrol the radio describes a stolen car by its colour and kind. A key stops a car ahead of you that fits. It may be the one, or somebody who did nothing."},
  {id = "radar_rare", label = "Now and then somebody is fast", default = true, help = "When everybody ahead of you keeps to the limit for minutes, one of them gets faster."},
  {id = "report", label = "A report after an arrest", default = true, help = "Three questions about what you saw. Two hours of the game later the verdict: all right brings four tenths more."},
  {id = "charges", label = "Choose the charges", default = true, help = "In testing. Instead of the questions: what you charge them with, and how each charge stands. What is backed up holds in court. Only your word holds less each time. What has nothing behind it falls."},
  {id = "search", label = "Search whoever you arrest", default = true, help = "After the cuffs you have 20 seconds. What you find is a fourth question in the report, and then all right brings six tenths more."},
  {id = "asks", label = "Questions in cuffs", default = true, help = "In testing. While the patrol car is on its way: was it you, who was with you, where is the rest. What they admit backs up the charge, and some lie. Nobody has to ask."},
  {id = "orders", label = "Orders to your backup", default = true, help = "In testing. A key beside an officer who came for you: come along, stay, watch whoever is in cuffs, or go. Without an order they do what makes sense."},
  {id = "station", label = "Offer a shift at every station", default = true, help = "Off: only when you took it from the job board."},
  {id = "bring", label = "Take prisoners in yourself", default = true, help = "In testing. Is your car near when the cuffs are on, a key beside them puts them onto your back seat. The nearest station takes them, and pays by the distance."},
  {id = "uniform", label = "A uniform for the shift", default = true, help = "In testing. Only the clothes, and off again when the shift ends. Do you wear one already, it stays."},
  {id = "dutycar", label = "A duty car for the shift", default = true, help = "In testing. A patrol car beside the road near the station. The siren key works in it. Wrecked, it costs standing."},
  {id = "stun", label = "A stun gun on duty", default = true, help = "In testing. The row and the key take it into your hand. What you had there before comes back when you put it away or go off duty."},
  {id = "inside", label = "The desk inside the station", default = true, help = "In testing. Your shift begins and ends inside, with the officer at the desk. All stations share the rooms of Hamlet, so it is dark for a moment longer elsewhere. Does the game not let you in, it is outside."},
  {id = "check", label = "Vehicle checks", default = true, help = "In testing. A key asks the radio about the car you look at. The same car always gets the same answer."},
  {id = "spikes", label = "Spike strips in a car chase", default = true, help = "In testing. After a minute of a chase the radio offers one, once in each. Only when nobody else is near the place."},
  {id = "block", label = "Roadblocks in a car chase", default = true, help = "In testing. The row and the key close half of the road ahead of the car you chase, once in each chase. Never a whole road."},
  {id = "tackle", label = "Bring down somebody who runs", default = true, help = "In testing. Sprint close behind an unarmed suspect, and a key brings them down. They lie for about six seconds: be beside them when they get up. Not beside a drop, water or a car."},
  {id = "order", label = "Orders from a distance", section = "After a chase", default = true, help = "In testing. Their car stands: say what they do, engine off, out, turn round, down on the ground. Each step makes it less likely that they run when you walk up. Without a word they get out and run, as ever."},
  {id = "front", label = "Right in front of you", section = "In front of you", default = true, help = "In testing. With Better Life > Street life and City traffic: what happens there on duty is offered to you. Say yes, and whoever did it is yours to catch."},
  {id = "front_every", label = "At most every", min = 3, max = 20, step = 1, default = 8, unit = "min"},
  {id = "front_snatch", label = "Thieves and muggers", default = true},
  {id = "front_fight", label = "Fights and angry drivers", default = true},
  {id = "front_thief", label = "Car thieves", default = true},
  {id = "front_shots", label = "Shots", default = true, help = "These do not wait for the minutes above."},
  {id = "front_small", label = "Quarrels, and somebody who waves", default = true},
  {id = "siren", label = "The siren on my car", section = "In testing", default = false, help = "For cars of your own; in the duty car the key below always works. Whether the game plays it on an ordinary car has not been seen."},
  {id = "checkpoint", label = "A checkpoint of my own", default = false, help = "Four cones at the road where you stand. One car after the other stops for you."},
  {id = "car", label = "Backup comes by patrol car", default = false, help = "Two officers with a siren, from a road out of your sight. When the car does not get through, they come on foot as always."},
}, function(id, on) if id == "radar" and not on then H.radar.reset("switched off") end if id == "stun" and not on then Z.back("switched off") end if id == "city" and not on then H.city.halt("switched off") end if id == "arc" and not on then H.arc.over() end if id == "inquiry" and not on then H.inquiry.over("switched off"); U.my.off = nil end if (id == "scene" or id == "truth") and not on then X.over("switched off") end if id == "search" and not on then Q.over("switched off") end if id == "siren" and not on then U.siren(false) elseif id == "checkpoint" and not on then U.pointOver("switched off") end end)
page:section("Keys")
page:key("desk", "The duty desk", nil, H.desk.open)
page:key("call", "Call me now", nil, radio)
page:key("backup", "Send backup", nil, backup)
page:key("spikes", "Spike strip ahead", nil, function() H.spikes.begin() end)
page:key("block", "Half a roadblock ahead", nil, function() H.block.begin() end)
page:key("stun", "Stun gun: take or put away", nil, Z.switch)
page:key("flash", "Stop the car ahead", nil, function() U.flash() end)
page:key("check", "Check vehicle", nil, function() H.check.begin() end)
page:key("radar", "Speed radar: hold or clear", nil, function() H.radar.key() end)
page:key("siren", "Siren on my car", nil, function() U.siren(not U.sirenOn()) end)
B.open()
if onDuty then schedule() end
