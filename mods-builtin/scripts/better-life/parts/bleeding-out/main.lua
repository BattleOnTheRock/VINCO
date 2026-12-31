-- Bleeding out: a part of Better Life. When your health runs out you lie on the ground first, and somebody can still help you.
--
--   the guard       the game takes a tenth of every hit (PED 0x3E81CFC1C0233E07, how much damage you take, for all 19 kinds, said again every half
--                   second), this part takes the other nine tenths one picture later. So it feels as always, and no single hit kills. What is left
--                   below FLOOR is no health any more: you go down. A hit of more than ten times what is left still kills: that is the game's death.
--   down            on the ground, held there, no damage at all, minutes on the line at the top, the picture turns dark red. In a car: in the seat
--   help            an officer who sees you, or somebody who walks by and phones. Then an ambulance: the one of Hospital, the one of City services,
--                   (or whoever is with you: Friends, Partner, Crew, Night out; the event "with")
--                   or without them, or when none gets through, the short way in the dark to the nearest of the twelve hospitals
--                   an officer gives first aid until then (aid.lua): the time may stand still, or run slower
--   the end         time over, or you hold the key: the guard goes, SET_ENTITY_HEALTH(you, 0), and the game does the rest
--   never           in a mission, in custody, under arrest, with God mode or Zero damage of the menu on; water and fire: the game's own death
--
-- Events: sends "bleeding_out" {guard, floor, down, left} once a second (floor: other parts take no health below it), "hospital_ask" with lying = true,
-- "service_ask", "clinic_take", "bill", "uninvited"; hears "health_taken" {by} (another part took health itself: that is no hit), "go_down" {why} (hunger or thirst took the rest: Needs), "hospital_state",
-- "service_state", "clinic_done", "ambulance", "custody", "own_arrest_state", "economy", "with", "wounds", "aid_handover" (an ambulance that is on its way already); sends "first_aid_state", "with_ask", "known_add" and "diary_line" once you are saved.
-- Measured in the game on 2026-12-24: the factor holds for shots, blasts and falls alike (a fall of 9 m: 101 without it, 10 with it; a blast: 75 and 8;
-- shots of 60 and 400: 6 and 40). Alive at 4 of 200. A fall of 16 m kills all the same. Not known: whether body armour takes a tenth, too.
local ID = "bleeding-out"
local FACTOR = 0.1                               -- the share of a hit that the game takes itself
local FLOOR = 0.10                               -- the share of your health at which you go down, and which is held while you lie there
local SOON = {20, 30}                            -- seconds from the call to the short way
local PATIENCE = 130000                          -- ms: an ambulance that is not with you by then does not come any more
local SEES_COP, SEES_ANY = 45, 25                -- metres from which an officer, or anybody else, finds you
local COP_TIME, PHONE_TIME = 3000, {8000, 12000} -- ms: an officer needs to be sure; somebody on the phone needs to explain
local HOLD_KEY = 1500                            -- ms to hold the key that gives up
local BILL = 220                                 -- dollars, for the short way without Injuries; before Economy's level of prices
local MINUTES = {2, 3, 5, 10}

local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local cfg
local function n(name, ...) return vh.native(name, ...) end
local function log(...) vh.log(ID .. ": " .. string.format(...)) end
local function say(text) vh.notify("Bleeding out: " .. text) end
local function runs(part) return vh.better ~= nil and vh.better.running(part) == true end
local function health(p) return n("ENTITY::GET_ENTITY_HEALTH", p) or 0, math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) or 1) end
local function setHealth(p, to) n("ENTITY::SET_ENTITY_HEALTH", p, math.floor(to), nil, false, false) end
local function floorOf(max) return math.max(1, math.floor(max * FLOOR + 0.5)) end
local function stars(p) return n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0 end
local function sees(a, b) return n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", a, b, true, false) == true end
local function rowOn(tab, ...)                   -- a switch of the menu, by any of its names
  if not vh.has("row_state") then return false end
  for _, row in ipairs({...}) do
    local ok, on = vh.row_state(tab, row)
    if ok then return on == true end
  end
  return false
end

-- ---------------------------------------------------------------------------------------------------- when this part keeps out
local custodyAt, arrestAt = -99999, -99999
vh.on("custody", function(_, v) if type(v) == "table" then custodyAt = v.on and vh.ticks() or -99999 end end)
vh.on("own_arrest_state", function(_, v)
  if type(v) == "table" then arrestAt = v.state ~= "over" and v.state ~= "refused" and vh.ticks() or -99999 end
end)
local quietTill = 0                              -- after a death or a load the guard waits for a moment
local zeroed = false                             -- the menu's Zero damage has these factors now: hands off
local modeAt = -99999                            -- a mode with rules of its own runs (Outbreak): it takes you back itself before you die
vh.on("mode_on", function(_, v) if type(v) == "table" then modeAt = v.on == true and vh.ticks() or -99999 end end)
local function inMode() return vh.ticks() - modeAt < 10000 end      -- said every three seconds; a mod that ended in the middle says no end
local function keepOut(ped, now)                 -- why nothing is done now, or nil
  zeroed = false
  if not cfg or not cfg.on then return "switched off" end
  if not ped or not S.alive(ped) or now < quietTill then return "not now" end
  if not vh.has("mission") or vh.mission() ~= false then return "a mission runs" end      -- nil: it cannot be told
  if inMode() then return "a mode of its own runs" end
  if now - custodyAt < 6000 then return "in custody" end
  if now - arrestAt < 6000 or n("PLAYER::IS_PLAYER_BEING_ARRESTED", ped, true) then return "under arrest" end
  if rowOn("Vitals", "Zero damage (all 19 damage types)", "Zero damage") then zeroed = true return "Zero damage is on" end
  if rowOn("Vitals", "God mode") then return "God mode is on" end
  if rowOn("Vitals", "Full damage proofs") then return "Full damage proofs is on" end
end

-- ---------------------------------------------------------------------------------------------------- the guard
local armed, why = nil, "not now"                -- the ped with our factors on; else why not
local last, pending, credit, creditAt = nil, 0, 0, 0
local down                                       -- nobody helps here: {ped, left, total, hold, ...}, see fall()
local fall, finish, die                          -- further down
local function factors(p, v)
  if not S.there(p) then return end
  for kind = 0, 18 do n("PED::_SET_PED_INDEXED_COMPONENT_FLOAT", p, kind, v) end
end
local function disarm(ped)
  if armed and not (zeroed and armed == ped) then factors(armed, 1.0) end
  armed, last, pending, credit = nil, nil, 0, 0
end
vh.on("health_taken", function(_, v)             -- hunger, blood or a rule of another part: it took the health itself
  local by = type(v) == "table" and tonumber(v.by) or 0
  if armed and by > 0 then credit, creditAt = credit + by, vh.ticks() end
end)
local nextHit = 0
local function guard(ped, now)                   -- every picture, while you are on your feet
  local h, max = health(ped)
  if h <= 0 then last, pending = nil, 0 return end
  local drop, before, floor = last and math.max(0, last - h) or 0, pending, floorOf(max)
  pending = drop
  if now - creditAt > 1000 then credit = 0 end
  local lost = drop
  if before > 0 then                             -- the drop of the picture before: by now everybody has told what was theirs
    local own = math.min(before, credit)
    credit = credit - own
    local rest = math.floor((before - own) * (1 / FACTOR - 1) + 0.5)
    if rest > 0 then
      lost = lost + rest
      h = math.max(floor, h - rest)
      setHealth(ped, h)
      if now >= nextHit then nextHit = now + 300 log("a hit: %d by the game, %d by this part, %d of %d left", before - own, rest, h, max) end
    end
  end
  last = h
  if lost > 0 and h <= floor then fall(ped, now, floor) end
end
local lies                                       -- "lies_down" was said: only while you do, because every mod with stage.lua listens
local function tell()
  local ped = S.me()
  local _, max = 0, 1
  if ped then _, max = health(ped) end
  vh.emit("bleeding_out", {guard = armed ~= nil, floor = armed and floorOf(max) or 0, down = down ~= nil, left = down and math.ceil(down.left / 1000) or nil})
  if down or lies then lies = down ~= nil or nil vh.emit("lies_down", {down = lies == true}) end
end

vh.on("go_down", function(_, v)                  -- starved, or dead with thirst: no hit, but the end of it is the same
  local ped = S.me()
  if down or not armed or armed ~= ped or not S.alive(ped) then return end
  local _, max = health(ped)
  log("down from %s", type(v) == "table" and tostring(v.why) or "another part")
  setHealth(ped, floorOf(max))
  fall(ped, vh.ticks(), floorOf(max))
  if down and type(v) == "table" and v.from == "needs" then down.dry = true end      -- no blood: first aid holds nothing
end)

-- ---------------------------------------------------------------------------------------------------- who is around
local isCop = load(vh.read_file("police.lua"), "=police")()(vh, function(...) return n(...) end)      -- by the model and by the group COP
local function usable(p)                         -- anybody of the street: not from the story, not from another mod, not held by one just now
  return S.alive(p) and n("PED::IS_PED_HUMAN", p) and not (vh.has("story_person") and vh.story_person(p)) and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p)
    and not S.taken(p)
end
local function giveBack(q)                       -- they go on with their own life
  S.claim(q.ped, false)                          -- the other mods may have them again
  if not S.alive(q.ped) then return end
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", q.ped, false)
  S.still(q.ped)
  if not q.cop then n("TASK::TASK_WANDER_STANDARD", q.ped, 10.0, 0) end
end
local function sendHome(d)
  for _, q in ipairs(d.people) do giveBack(q) end
  d.people, d.caller = {}, nil
end
local function come(d, p, now, cop)              -- they walk to you
  local q = {ped = p, key = tostring(p), cop = cop, at = now, near = 2.2 + #d.people * 0.7}
  d.people[#d.people + 1] = q
  S.claim(p)                                     -- said to the stage: no other mod takes the same passer-by meanwhile ("person_held")
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
  n("TASK::TASK_GO_TO_ENTITY", p, d.ped, -1, q.near, cop and 2.0 or 1.6)
  return q
end
local care = load(vh.read_file("aid.lua"), "=aid")()(vh, {S = S, n = n, log = log, F = load(vh.read_file("firstaid.lua"), "=firstaid")()(vh), come = come, giveBack = giveBack, isCop = isCop, usable = usable, on = function() return cfg and cfg.police end, passers = function() return cfg and cfg.passers and cfg.press end})

-- ---------------------------------------------------------------------------------------------------- down
local function ignored(p, on)                    -- the shooting ends; the menu's own switches stay as they are
  if on or not rowOn("Crowd", "Everyone ignores you") then n("PLAYER::SET_EVERYONE_IGNORE_PLAYER", p, on) end
  if on or not rowOn("Wanted", "Police ignore you") then n("PLAYER::SET_POLICE_IGNORE_PLAYER", p, on) end
end
local function loosen(d, up)                     -- free to be moved, out of the posture; up: at once, somebody carries you
  if d.limpAt then d.limpAt = nil if up and S.alive(d.ped) and not S.car(d.ped) then n("TASK::CLEAR_PED_TASKS_IMMEDIATELY", d.ped, true, false) end end
  if d.held then d.held = nil if S.there(d.ped) then n("ENTITY::FREEZE_ENTITY_POSITION", d.ped, false) end end
  if d.pose then d.pose = nil S.still(d.ped) end
end
local function engine(d, on)
  local car = d.car
  if not on then return n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, false, true, true) end
  d.car = nil
  if car and d.driver and S.there(car) then      -- it runs again when you still sit in it, else it starts when somebody gets in
    n("VEHICLE::STOP_BRINGING_VEHICLE_TO_HALT", car)
    n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, S.there(d.ped) and S.car(d.ped) == car, true, false)
  end
end
local function burning(ped)                      -- a car on fire with you in it
  local car = S.car(ped)
  return car ~= nil and (n("FIRE::IS_ENTITY_ON_FIRE", car) == true or n("ENTITY::IS_ENTITY_DEAD", car) == true)
end
local function wet(ped) return n("ENTITY::IS_ENTITY_IN_WATER", ped) == true and (n("ENTITY::GET_ENTITY_SUBMERGED_LEVEL", ped) or 1) > 0.45 end
local stopThem                                   -- the pursuit ends where you lie
function fall(ped, now, hold)
  if down then return end
  down = {ped = ped, since = now, total = MINUTES[cfg.minutes] * 60000, hold = hold, people = {}, tries = 0, given = 0, nextSay = 0, nextKeep = 0, nextLook = now + 1500}
  local d = down
  d.left = d.total
  if wet(ped) then return die("in the water") end
  if burning(ped) then return die("in a burning car") end
  factors(ped, 0.0)
  if n("FIRE::IS_ENTITY_ON_FIRE", ped) then n("FIRE::STOP_ENTITY_FIRE", ped, false, false) end
  ignored(ped, true)
  n("WEAPON::SET_CURRENT_PED_WEAPON", ped, 0x5595784F, true, 0, false, false, 0)
  if cfg.police and stars(ped) > 0 then stopThem(d, now) end      -- they went on shooting, and each hit made you get up and fall again (2026-12-29)
  local at = S.pos(ped)
  log("down at %.1f, %.1f, %.1f with %d stars, %s, %.0f s", at.x, at.y, at.z, stars(ped), S.car(ped) and "in a vehicle" or "on foot", d.total / 1000)
  vh.note{kind = "alarm", title = "You are down", text = "You are bleeding out. Somebody has to find you"}
  S.called()
  tell()
  vh.emit("with_ask", {})
end
vh.on("with", function(_, v)                     -- whoever goes with you does not stand there and watch
  if down and type(v) == "table" and v.kind ~= "pet" and v.kind ~= "fare" and (tonumber(v.n) or 0) > 0 then
    down.mate = type(v.names) == "table" and type(v.names[1]) == "string" and v.names[1]:sub(1, 24) or "Your company"
  end
end)
local function callOff(a)                        -- the ambulance that was asked for turns back
  if a.way == "hospital" then vh.emit("hospital_stop", {id = a.id}) elseif a.way == "city" then vh.emit("service_done", {id = a.id}) end
end
-- The one end of lying there, whatever the reason. o.load: nothing is touched; o.heal: a share of your health to go on with; o.calls: the ambulance turns back.
-- o.dead (with o.load): the game's own death. The body is left to the game, but that nobody sees you and that you are held was ours: given back.
function finish(text, o)
  local d = down
  if not d then return end
  o = o or {}
  down = nil
  care.over(d)
  vh.task_line(ID)
  if d.talk then vh.note_close(d.talk) end
  if o.saved then                                -- who found you is somebody you know from now on
    vh.emit("diary_line", {from = ID, text = d.called == "friend" and d.mate .. " stayed with you when you bled" or d.called == "officer" and "An officer found you in time" or "A stranger found you in time"})
    -- the paper: a life saved. Not when Hospital carried you, it tells of its own patients
    if not (d.aid and d.aid.way == "hospital") then S.news("Somebody who lay bleeding in " .. S.area() .. " was found in time", {kind = "people"}) end
    local f = d.found
    if f and f.name and d.called == "passer-by" then vh.emit("known_add", {from = ID, who = f.key, name = f.name, model = f.model, note = "called the ambulance for you"}) end
  end
  if d.dark then vh.dim(0, 600) end
  if o.calls and d.aid then callOff(d.aid) end
  if not o.load then
    sendHome(d)
    loosen(d)
    engine(d, true)
    if S.there(d.ped) then
      ignored(d.ped, false)
      factors(d.ped, armed == d.ped and FACTOR or not zeroed and 1.0 or 0.0)
      if o.heal and S.alive(d.ped) then
        local h, max = health(d.ped)
        if h < max * o.heal then setHealth(d.ped, max * o.heal) end
      end
    end
  elseif o.dead then                             -- the same world goes on: whoever came to help is still there
    sendHome(d)
    if S.there(d.ped) then
      ignored(d.ped, false)
      if d.held then n("ENTITY::FREEZE_ENTITY_POSITION", d.ped, false) end
    end
  else for _, q in ipairs(d.people) do S.claim(q.ped, false) end      -- another world: nobody is touched, but nobody stays held by us either
  end
  last, pending, credit = nil, 0, 0
  log("no longer down after %.0f s: %s", (vh.ticks() - d.since) / 1000, text)
  tell()
end
function die(text)                               -- the real one: everything of ours goes first
  local d = down
  if not d then return end
  finish("death, " .. text, {calls = true})
  if armed then factors(armed, 1.0) armed = nil end
  why, quietTill = "not now", vh.ticks() + 8000
  setHealth(d.ped, 0)
  vh.after(1500, function() if S.alive(d.ped) and S.me() == d.ped then log("the game did not let you die: health %d", (health(d.ped))) end end)
end

-- You lie as after a fall in a fight: the game lets go of your body, and is told so again before it would get up. The posture that was used until
-- 2026-12-29 ended by itself after two seconds, and you stood there bleeding until it began anew. It is what is left when the game says no.
local LIMP, AGAIN, BEGINS = 6000, 4000, 900      -- ms: for so long; told again; until it has to be seen
local function limp(d, now)                      -- true: your body lies there, or is about to
  if d.limp == false or not vh.has("go_limp") then return false end
  local lies = n("PED::IS_PED_RAGDOLL", d.ped) == true
  if d.limpAt then
    if lies then d.missed = 0 elseif now - d.limpAt < BEGINS then return true
    else
      d.missed = (d.missed or 0) + 1
      if d.missed > 4 then d.limp = false log("the body does not stay down: the posture instead") return false end
    end
    if lies and now - d.limpAt < AGAIN then return true end
  end
  if d.held then d.held = nil n("ENTITY::FREEZE_ENTITY_POSITION", d.ped, false) end
  local ok, why = vh.go_limp(d.ped, LIMP, LIMP + 1000)
  if ok ~= true then d.limp = false log("the game keeps you on your feet (%s): the posture instead", tostring(why)) return false end
  if not d.limpAt then log("your body lies loose") end
  d.limpAt = now
  return true
end
-- Where you lie: loose, held in the posture, or in the seat with the engine off. Twice a second.
local function keep(d, now)
  local ped = d.ped
  if d.away then return end                      -- somebody carries you
  factors(ped, 0.0)
  local car = S.car(ped)
  if car then
    if d.car ~= car then
      loosen(d)
      d.car, d.driver = car, n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == ped
    end
    if not n("ENTITY::IS_ENTITY_IN_AIR", car) then d.air = nil
    else                                         -- a jump lands, a helicopter without a pilot does not
      d.air = d.air or now
      if now - d.air > 10000 then return die("in the air") end
    end
    if d.driver and not d.air then
      if (n("ENTITY::GET_ENTITY_SPEED", car) or 0) > 0.5 then n("VEHICLE::BRING_VEHICLE_TO_HALT", car, 6.0, 1, false, false) end
      engine(d, false)
    end
    return
  end
  if d.car then engine(d, true) end
  if limp(d, now) then return end
  if not d.held then                             -- wait until the fall is over
    d.fell = d.fell or now
    if n("ENTITY::IS_ENTITY_IN_AIR", ped) then d.landed = nil if now - d.fell < 25000 then return end end
    d.landed = d.landed or now
    if (n("PED::IS_PED_RAGDOLL", ped) or (n("ENTITY::GET_ENTITY_SPEED", ped) or 0) > 0.6) and now - d.landed < 8000 then return end
    d.held, d.fell = true, nil
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
  end
  if d.pose and d.lay and not S.runs(ped, d.pose) then d.lay, d.pose, d.poseAt = nil, nil, 0 end      -- got up: down again at once
  if not d.pose and now >= (d.poseAt or 0) and d.tries < 40 then
    d.tries, d.poseAt = d.tries + 1, now + 6000
    d.pose = S.pose(ped, "out_cold", function(name, ok)
      if down ~= d then return end
      log("lying down, %s: %s", tostring(name), ok and "it holds" or "the game did not start it")
      if ok then d.pose, d.lay = name, true else d.pose = nil end
    end)
  end
  if not n("PED::IS_PED_USING_ANY_SCENARIO", ped, false) then return end
  local w = vh.weapon and vh.weapon(ped)
  if w and w ~= 0 and w ~= 0x5595784F then n("WEAPON::SET_CURRENT_PED_WEAPON", ped, 0x5595784F, true, 0, false, false, 0) end
end

-- ---------------------------------------------------------------------------------------------------- somebody finds you
local NAMES = {"Alex", "Sam", "Robin", "Casey", "Morgan", "Riley", "Jamie", "Taylor", "Drew", "Quinn"}
local function clearStars(d)
  if stars(d.ped) > 0 then
    if not d.cleared then log("%d stars gone, the police call an ambulance", stars(d.ped)) end
    d.cleared = (d.cleared or 0) + 1
    vh.emit("wanted_hurt", {from = ID, level = stars(d.ped)})      -- Police Supremacy: they wait until you are looked after
    n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", d.ped)
  end
end
function stopThem(d, now)                         -- those who are near; when none is, the stars stay until somebody finds you
  for _, p in ipairs(vh.nearby_people(40, 48)) do
    if isCop(p) and S.alive(p) then
      if not d.hunted then d.hunted, d.nextLook = now, now end
      if usable(p) then n("TASK::CLEAR_PED_TASKS", p, false, false) end
    end
  end
end
local function called(d, who, now)
  d.called, d.askAt, d.found = who, now + 800, d.caller      -- they go home before you are safe
  clearStars(d)                                  -- no ambulance drives into a shooting
  log("an ambulance is called by %s, %.0f s after you went down", who, (now - d.since) / 1000)
  vh.note{kind = "info", title = "Ambulance", text = who == "friend" and d.mate .. " calls an ambulance for you" or who == "officer" and "The police call an ambulance for you" or "Somebody calls an ambulance for you"}
end
local function look(d, now)
  local at, cop, copFar, others = S.pos(d.ped), nil, nil, {}
  local mine = {}
  for i = #d.people, 1, -1 do
    local q = d.people[i]
    if S.alive(q.ped) then mine[q.key] = q else S.claim(q.ped, false) table.remove(d.people, i) if d.caller == q then d.caller = nil end if d.officer == q then d.officer = nil end end
  end
  -- Whether somebody sees you is a ray through the world: asked last, and only of those who could still come. Once an officer is with you,
  -- or three people are, nobody is looked for.
  local wantCop, wantOthers = cfg.police and not d.officer, cfg.passers and not d.officer and #d.people < 3
  for _, p in ipairs((wantCop or wantOthers) and vh.nearby_people(SEES_COP, 48) or {}) do
    if not mine[tostring(p)] and usable(p) then
      local far = S.far(S.pos(p), at)
      if isCop(p) then if wantCop and (not cop or far < copFar) and (d.hunted or sees(p, d.ped)) then cop, copFar = p, far end
      elseif wantOthers and far <= SEES_ANY and not S.car(p) and not n("PED::IS_PED_IN_COMBAT", p, d.ped) and sees(p, d.ped) then others[#others + 1] = {p, far} end
    end
  end
  if d.hunted and not cop and not d.officer then clearStars(d) end
  if cop and cfg.police and not d.officer then
    d.officer = come(d, cop, now, true)
    if S.car(cop) then n("TASK::TASK_LEAVE_ANY_VEHICLE", cop, 0, 0) d.officer.out = now + 3500 end
    clearStars(d)
    log("an officer found you, %.0f m away", copFar)
    vh.note{kind = "info", title = "Police", text = "An officer has found you"}
  end
  if cfg.passers and not d.officer then
    table.sort(others, function(a, b) return a[2] < b[2] end)
    for _, o in ipairs(others) do
      if #d.people >= 3 then break end
      local q = come(d, o[1], now, false)
      log("somebody comes closer, %.0f m away", o[2])
      if not d.caller then d.caller = q end
    end
    if not d.caller and d.people[1] and not d.people[1].wont then d.caller = d.people[1] end
    if d.caller and d.caller.wont then           -- the next one, who may be braver; when nobody is left, the first one does it after all
      d.caller = nil
      for _, q in ipairs(d.people) do if not q.wont then d.caller = q break end end
      if not d.caller and #d.people >= 3 and now - (d.people[1].wont or now) > 25000 then d.caller = d.people[1] d.caller.wont, d.caller.sure = nil, true end
    end
    local c = d.caller
    if c and not c.name then c.name, c.model = NAMES[(now // 1000) % #NAMES + 1], S.keep(c.ped) end
  end
end
-- They talk to you, twice at the most: whoever answers stays awake a little longer.
local WORDS = {{"Can you hear me? Stay with me!", "I hear you.", "It hurts."}, {"Do not close your eyes. Help is coming. What is your name?", "Tell them your name.", "Is it bad?"}}
local AWAKE = 20000                              -- ms an answer is worth
local function speak(d, q, now)
  local w = WORDS[(d.spoke or 0) + 1]
  if not cfg.talk or not w or d.talk or d.still or now < (d.speakAt or 0) then return end
  d.spoke, d.speakAt = (d.spoke or 0) + 1, now + 25000
  d.talk = vh.talk{urgent = true, name = q.cop and "Officer" or q.name or "Passer-by", ped = q.ped, text = w[1], seconds = 10, level = 4, options = {{id = "a", text = w[2]}, {id = "b", text = w[3]}}, on_answer = function(id)
    if down ~= d then return end
    d.talk = nil
    if id then
      d.left = math.min(d.total, d.left + AWAKE)
      log("answered: %.0f s left", d.left / 1000)
    end
  end}
end
local ONLINE = 10000                             -- the voice on the emergency line: less than somebody who holds your hand, three times at the most
vh.on("aid_line", function(_, v)
  local d = down
  if not d or type(v) ~= "table" or not d.aid or v.id ~= d.aid.id or (d.online or 0) >= 3 then return end
  d.online = (d.online or 0) + 1
  d.left = math.min(d.total, d.left + ONLINE)
  log("on the emergency line (%s): %.0f s left", tostring(v.what), d.left / 1000)
end)
local WONT = 0.4                                 -- the share of those who only watch
local function helpers(d, now)                   -- what those who came do; the officer or one of the others phones
  for i, q in ipairs(d.people) do
    if S.alive(q.ped) then
      if q.out and now >= q.out then q.out = nil n("TASK::TASK_GO_TO_ENTITY", q.ped, d.ped, -1, q.near, 2.0) end
      if now - (q.keptAt or 0) > 1500 then       -- the blood and the shots before sent some of them running again (2026-12-30)
        q.keptAt = now
        S.claim(q.ped)
        if n("PED::IS_PED_FLEEING", q.ped) == true and (q.calmed or 0) < 4 then
          q.calmed, q.there, q.pose, q.at = (q.calmed or 0) + 1, nil, nil, now
          n("TASK::CLEAR_PED_TASKS_IMMEDIATELY", q.ped, true, false)
          n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", q.ped, true)
          n("TASK::TASK_GO_TO_ENTITY", q.ped, d.ped, -1, q.near, q.cop and 2.0 or 1.6)
        end
      end
      local calls = not d.called and (q == d.officer or not d.officer and q == d.caller)
      if not q.role and not q.there and not q.out and (S.far(S.pos(q.ped), S.pos(d.ped)) < q.near + 1.5 or now - q.at > 15000) then
        q.there = now
        n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", q.ped, d.ped, 1200, 0.0, 0.0, 0.0)
      end
      if calls and q.there and not q.cop and not q.sure then      -- not everybody who stands there phones
        if math.random() < WONT then
          q.wont, calls = now, false
          log("somebody only watches")
        else q.sure = true end
      end
      if not q.role and q.there and not q.pose and now - q.there > 1200 then      -- a role: aid.lua has them
        q.pose = calls and "phone" or q.cop and "guard" or i == 2 and "inspect" or "wait"
        S.pose(q.ped, q.pose)
        q.till = now + (q.cop and COP_TIME or math.random(PHONE_TIME[1], PHONE_TIME[2]))
      end
      if q.there and q.pose and i == (#d.people > 1 and 2 or 1) and now - q.there > 3000 then speak(d, q, now) end
      if calls and q.pose and q.pose ~= "phone" then q.pose = nil q.there = now end      -- the one before them is gone
      if calls and q.pose == "phone" and now >= q.till then called(d, q.cop and "officer" or "passer-by", now) end
    end
  end
end

-- ---------------------------------------------------------------------------------------------------- the ambulance
local HOSPITALS = {}
for line in (vh.read_file("hospitals.txt") or ""):gmatch("[^\r\n]+") do
  local id, name, x, y, z = line:match("^([a-z]+)|([^|]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)")
  if id then HOSPITALS[#HOSPITALS + 1] = {id = id, name = name, x = tonumber(x), y = tonumber(y), z = tonumber(z)} end
end
local function nearest(p)
  local best, bestD
  for _, h in ipairs(HOSPITALS) do local far = S.far(p, h) if not bestD or far < bestD then best, bestD = h, far end end
  return best, bestD
end
local economyAt = -99999
vh.on("economy", function() economyAt = vh.ticks() end)
-- bills.lua: to Economy when it runs; else from the wallet, else from the account; only when neither holds it the rest is written off.
-- A payment the game refuses waits and is tried again.
local bills = load(vh.read_file("bills.lua"), "=bills")()(vh, ID, {economy = function() return vh.ticks() - economyAt < 10000 end, kind = "medical", minute = S.minute, account = function() return cfg ~= nil and cfg.account == true end})
local function charge(what, sum) return bills.say(bills.charge("Ambulance", what, sum)) end
-- The short way: dark, and you are at the nearest hospital. With Injuries it does all of that, wounds and bill included.
local function shortWay(d)
  local h, far = nearest(S.pos(d.ped))
  local a = d.aid
  callOff(a)
  a.way, a.state, d.still, d.away, d.dark = "short", "dark", true, true, true
  sendHome(d)
  log("the short way to %s, %.0f m", h and h.name or "nowhere", far or 0)
  vh.after(0, function()
    local ped = d.ped
    local function on(ms) vh.wait(ms) return down == d and S.me() == ped and S.alive(ped) end
    vh.dim(1, 700, "The ambulance takes you to a hospital")
    if not on(900) then return end
    loosen(d, true)
    if S.car(ped) then n("PED::_WARP_PED_OUT_OF_VEHICLE", ped) if not on(200) then return end end
    if d.car then engine(d, true) end
    if runs("injuries") then
      a.clinic = nil
      vh.emit("clinic_take", {from = "Ambulance", fee = S.cost(BILL)})
      for _ = 1, 225 do
        if a.clinic ~= nil then break end
        if not on(200) then return end
      end
      if a.clinic then return finish("brought to " .. tostring(a.name) .. ", Injuries looks after you", {heal = 1.0, saved = true}) end
      log("Injuries takes nobody now")
    end
    if not h then return finish("no hospital is known, the medics treated you here", {heal = 1.0}) end
    d.held = true
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
    local function put(p)
      n("STREAMING::REQUEST_COLLISION_AT_COORD", {x = p.x, y = p.y, z = p.z})
      n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", ped, {x = p.x, y = p.y, z = p.z}, false, false, false, 0.0)
    end
    local function ground() for i = 1, 40 do if not on(200) then return false end if i > 2 and n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", ped) then break end end return true end
    put{x = h.x, y = h.y, z = h.z + 1.0}
    if not ground() then return end
    local road, way
    for _ = 1, 24 do                             -- far away the game does not know the roads there, and after a jump not at once (2026-12-25)
      road, way = vh.road_near(S.pos(ped), 150)
      if road and S.far(road, h) > 150 then road = nil end      -- one from where you were
      if road then break end
      if not on(500) then return end
    end
    if road then                                 -- beside the road, on the side of the building
      local at = S.beside(road, h, way, 7)
      put{x = at.x, y = at.y, z = road.z + 2.4}      -- the ground beside a road may be higher than the road
      if not ground() then return end
    end
    vh.emit("ambulance", {})
    if not on(300) then return end
    if n("CLOCK::GET_CLOCK_HOURS") then n("CLOCK::ADD_TO_CLOCK_TIME", 1, 30, 0) end
    local sum = S.cost(BILL)
    finish("brought to " .. h.name, {heal = 1.0, saved = true})
    vh.note{kind = "receipt", title = h.name, text = "You have been treated. " .. charge("ambulance and treatment", sum), amount = "$" .. sum}
  end)
end
local seq = 0
local function ask(d, now)                       -- the next way that is there
  d.aid = d.aid or {tries = 0}
  local a = d.aid
  seq = seq + 1
  a.id, a.at, a.state = ID .. ":" .. now .. ":" .. seq, now, "asked"
  local at = S.pos(d.ped)
  at = {x = at.x, y = at.y, z = at.z}
  if a.tries < 3 and runs("hospital") then
    a.way = "hospital"
    vh.emit("hospital_ask", {id = a.id, from = ID, who = "player", ped = tostring(d.ped), hurt = 95, at = at, lying = true})
  elseif a.tries < 3 and runs("city-services") then
    a.way = "city"
    vh.emit("service_ask", {id = a.id, from = ID, kind = "ambulance", at = at, text = "Ambulance for you"})
  else
    a.way, a.state, a.due, d.still = "short", "waiting", now + math.random(SOON[1], SOON[2]) * 1000, true
  end
  log("asked: %s", a.way)
end
local function refused(d, now, text)             -- again in a moment, then the short way
  local a = d.aid
  log("%s: %s", a.way, text)
  a.tries, a.state, d.askAt = a.tries + 1, "again", now + 3000
end
local CARRIED = 120000                            -- ms in the hands of the Hospital part without a word of it
local function aid(d, now)
  local a = d.aid
  if d.away and a and a.state == "carried" and (not runs("hospital") or now - (a.heardAt or now) > CARRIED) then      -- switched off or broken while it carried you: nobody would ever say "over"
    log("carried, and the Hospital part %s: the short way", runs("hospital") and "has said nothing for two minutes" or "is off")
    d.away = nil
    return shortWay(d)
  end
  if not d.called or d.away or now < d.askAt then return end
  if not a or a.state == "again" then return ask(d, now) end
  if a.state == "waiting" then if now >= a.due then shortWay(d) end return end
  if a.state == "asked" and now - a.at > 2500 then return refused(d, now, "no answer") end
  if a.state == "coming" and now - a.at > PATIENCE then
    log("the ambulance has not reached you in %.0f s", PATIENCE / 1000)
    return shortWay(d)
  end
  if a.state == "working" and a.way == "city" and now - a.workAt > 8000 then      -- treated where you lie; then on to the hospital
    a.state = "treated"
    vh.emit("ambulance", {})
    return shortWay(d)
  end
  if a.state == "working" and now - a.workAt > 60000 then return shortWay(d) end
end
local function outOfCar(d)                       -- the medics get you out of the seat
  local ped = d.ped
  if not S.car(ped) then return end
  n("PED::_WARP_PED_OUT_OF_VEHICLE", ped)
  engine(d, true)
  d.tries, d.poseAt = 0, 0
end
vh.on("hospital_state", function(_, v)
  local d = down
  local a = d and d.aid
  if type(v) ~= "table" or not a or v.id ~= a.id or a.way ~= "hospital" then return end
  local now, s = vh.ticks(), v.state
  a.heardAt = now
  if s == "none" then return refused(d, now, "nobody can come") end
  if s == "coming" then a.state = "coming"
  elseif s == "loading" then                     -- they kneel beside you: the clock stands
    a.state, a.workAt, d.still = "working", now, true
    outOfCar(d)
  elseif s == "lifting" or s == "dark" then
    a.state, d.still, d.away = "carried", true, true
    sendHome(d)
    loosen(d, true)
  elseif s == "driving" or s == "arrived" or s == "treated" then finish("in the hands of the ambulance", {heal = 0.4, saved = true})
  elseif s == "over" and not d.dark then
    d.away = nil
    log("the ambulance is gone without you")
    shortWay(d)
  end
end)
vh.on("service_state", function(_, v)
  local d = down
  local a = d and d.aid
  if type(v) ~= "table" or not a or v.id ~= a.id or a.way ~= "city" or d.away then return end
  local now, s = vh.ticks(), v.state
  if s == "none" then return refused(d, now, tostring(v.text or "nobody can come")) end
  if s == "coming" or s == "near" then a.state = "coming"
  elseif s == "here" or s == "working" then
    if a.state ~= "working" then a.state, a.workAt, d.still = "working", now, true outOfCar(d) end
  elseif s == "gone" and a.state ~= "treated" then log("the ambulance is gone without you") shortWay(d) end
end)
vh.on("aid_handover", function(_, v)             -- you went down while officers were with you: the ambulance they called is yours (City services, wounded.lua)
  local d = down
  if not d or d.aid or type(v) ~= "table" or type(v.id) ~= "string" or v.way ~= "hospital" and v.way ~= "city" then return end
  local now = vh.ticks()
  if not d.called then d.called, d.askAt = "officer", now clearStars(d) end
  d.aid = {tries = 0, id = v.id, way = v.way, at = now, heardAt = now, state = v.state == "coming" and "coming" or v.state == "here" and "working" or "asked", workAt = now}
  if v.state == "here" then d.still = true end
  log("the ambulance that is on its way already comes for you: %s", v.way)
end)
vh.on("clinic_done", function(_, v)
  local a = down and down.aid
  if a and a.state == "dark" and type(v) == "table" then a.clinic, a.name = v.ok == true, v.name end
end)
vh.on("ambulance", function()                    -- somebody else's medics are with you: one you called yourself
  if down and not down.aid then vh.after(500, function() if down and not down.aid then finish("looked after by an ambulance", {heal = 0.6}) end end) end
end)

-- ---------------------------------------------------------------------------------------------------- the clock
local SPACE = vh.key_code("SPACE")
local function giveKey() local v = vh.store.get("key.giveup", nil) return math.type(v) == "integer" and v or SPACE end
local STEP = {asked = "An ambulance has been called", again = "An ambulance has been called", coming = "An ambulance is on its way", waiting = "An ambulance is on its way", working = "The medics look after you"}
local function line(d)
  local a = d.aid
  local mid = a and STEP[a.state] or d.called and "An ambulance has been called" or d.officer and "An officer has found you" or d.caller and "Somebody has seen you"
    or giveKey() == SPACE and "Hold Space to give up" or giveKey() ~= 0 and "Hold your key to give up" or "Nobody has seen you yet"
  local s = math.ceil(d.left / 1000)
  vh.task_line(ID, {left = care.word(d) or "You are bleeding out", mid = d.given > 0 and "You let go" or mid, right = string.format("%d:%02d", s // 60, s % 60), warn = true,
    progress = d.given > 0 and math.min(1, d.given / HOLD_KEY) or d.left / d.total})
end
local before = vh.ticks()
vh.every(250, function()
  local now = vh.ticks()
  local dt = math.min(1000, now - before)
  before = now
  local d = down
  if not d or vh.paused() then return end
  if S.me() ~= d.ped then return finish("another character", {calls = true}) end
  if not S.alive(d.ped) then return finish("the game's own death", {load = true, dead = true}) end
  if not d.away then
    if burning(d.ped) then return die("in a burning car") end
    if wet(d.ped) and not S.car(d.ped) then return die("in the water") end
  end
  if now >= d.nextKeep then d.nextKeep = now + 500 keep(d, now) end
  -- The stars come back while they stand over you, and they shot on for 40 s (2026-12-29): looked at every second until somebody has you.
  if cfg.police and not d.away and now >= (d.nextStop or 0) and stars(d.ped) > 0 then
    d.nextStop = now + 1000
    stopThem(d, now)
    if d.hunted or d.called then clearStars(d) end
  end
  if d.hunted and not d.called and now - d.hunted > 6000 then called(d, "officer", now) end      -- they shot you: they call, whether one of them comes close or not
  if not d.called and now >= d.nextLook then d.nextLook = now + 1000 look(d, now) end
  if d.mate and cfg.friends and not d.called and now - d.since > 4000 then called(d, "friend", now) end
  if not d.away then helpers(d, now) end
  aid(d, now)
  if down ~= d or d.away then vh.task_line(ID) return end
  local pace = care.tick(d, now)
  if not d.still then d.left = d.left - dt * pace end
  if d.left <= 0 then return die("nobody came in time") end
  line(d)
  if now >= d.nextSay then d.nextSay = now + 60000 S.called() end
end)
local function arm()                             -- the factors are said again, as the menu does it: a new ped or a load forgets them
  local now, ped = vh.ticks(), S.me()
  if vh.paused() then return end
  if armed and armed ~= ped then disarm(ped) end
  local no = keepOut(ped, now)
  if no then
    if down and down.ped == ped and not (down.away and no == "not now") then finish(no, {calls = true, heal = 0.3}) end
    if armed then log("the guard is off: %s", no) disarm(ped) tell() end
  else
    if not armed then log("the guard is on") end
    armed = ped
    if not down then factors(ped, FACTOR) end
  end
  why = no
end
vh.every(500, function() arm() end)               -- by its name, so that the test can run it
vh.every(1000, tell)

local MOVES = {}
for _, name in ipairs({"INPUT_MOVE_LR", "INPUT_MOVE_UD", "INPUT_SPRINT", "INPUT_AIM", "INPUT_JUMP", "INPUT_ENTER", "INPUT_ATTACK", "INPUT_CONTEXT", "INPUT_PICKUP", "INPUT_LOOT"}) do MOVES[#MOVES + 1] = vh.joaat(name) end
local frameAt = vh.ticks()
vh.on_frame(function()
  local now = vh.ticks()
  local dt = math.min(200, now - frameAt)
  frameAt = now
  if vh.paused() then return end
  local d = down
  if not d then
    if armed and S.me() == armed and S.alive(armed) then guard(armed, now) else last, pending = nil, 0 end
    return
  end
  if not S.alive(d.ped) then return end
  local h, max = health(d.ped)
  if d.aid and (d.aid.state == "working" or d.away) then if h > d.hold then d.hold = h elseif h < d.hold then setHealth(d.ped, d.hold) end      -- treated: what they give stays
  elseif h > d.hold + max * 0.4 then return finish("your health was filled", {calls = true})      -- with a row of the menu, or by another mod
  elseif h ~= d.hold then setHealth(d.ped, d.hold) end
  if not d.away then for _, c in ipairs(MOVES) do n("PAD::DISABLE_CONTROL_ACTION", 0, c, true) end end
  if cfg.grey and not d.dark then                -- blood red with a slow beat, and the less time there is the darker it gets
    local gone = math.max(0, math.min(1, 1 - d.left / d.total))
    local red = math.floor(88 - 72 * gone)
    vh.draw_rect(0, 0, 1, 1, red << 24 | math.floor(46 + 158 * gone ^ 1.4 + 12 * math.sin(now / (450 - 150 * gone))))
  end
  local key = giveKey()
  local held = key ~= 0 and vh.key_down(key) == true
  if not held then d.free = true end             -- the hand brake or a jump you were still holding does not count
  if d.still or not held or not d.free then d.given = 0
  else
    d.given = d.given + dt
    if d.given >= HOLD_KEY then return die("you gave up") end
  end
end)

vh.on("player_died", function()
  if down then finish("the game's own death", {load = true, dead = true}) end
  armed, last, pending, credit, quietTill = nil, nil, 0, 0, vh.ticks() + 4000
end)
local function loaded()                           -- another save: how healthy you are there is its own matter
  if not down then return end
  local ped = S.me()
  finish("a load", {load = true})
  if ped then ignored(ped, false) n("ENTITY::FREEZE_ENTITY_POSITION", ped, false) end
end
vh.on("player_spawned", function(_, v)
  if type(v) == "table" and v.why == "switch" then      -- the body you leave gets the game's own damage back, or it would hardly ever die
    if down then finish("another character", {calls = true}) end
    disarm()
  end
  loaded()
  armed, last, pending, credit, quietTill = nil, nil, 0, 0, vh.ticks() + 2000
end)
local function ended(why)                         -- by its name, so that the test can run it
  if why == "load" or why == "undo" or why == "fresh" then loaded() end
  if down then finish("switched off", {calls = true, heal = 0.3}) end
  disarm()
  vh.emit("bleeding_out", {guard = false, floor = 0, down = false})
  if lies then lies = nil vh.emit("lies_down", {down = false}) end
end
vh.on_stop(function(why) ended(why) end)

-- ---------------------------------------------------------------------------------------------------- page
local function giveUp() if down and not down.away then die("you gave up") else say("you are not down") end end
local page = vh.page("Bleeding out")
if not (page.settings and page.key and page.status) then  -- another host: without the page and its key nobody could give up, so nothing is held back
  cfg = {on = false, minutes = 3}
  return page:info("This needs VINCO's menu. You die as in the game.")
end
page:section("Now")
page:status("You", function()
  if not down then return "on your feet" end
  local s = math.ceil(down.left / 1000)
  return string.format("down, %d:%02d left", s // 60, s % 60)
end)
page:status("Help", function()
  local d = down
  if not d then return "-" end
  return d.away and "you are carried" or d.aid and STEP[d.aid.state] or d.called and "An ambulance has been called" or d.officer and "An officer has found you" or d.caller and "Somebody has seen you" or "Nobody has seen you yet"
end)
page:status("Bills that wait (in testing)", function() return bills.word() end)      -- in testing: a payment the game refused is kept and tried again
page:status("Ready", function() return armed and "yes" or why and why ~= "not now" and "not now: " .. why or "not now" end)
page:action("Give up", giveUp)
page:help("Only while you are down: the game's own death at once, and you wake up in hospital.")
cfg = page:settings({
  {id = "on", label = "Bleed out instead of dying at once", section = "When your health runs out", default = true, help = "Off: you die at once, as in the game."},
  {id = "minutes", label = "How long you have", options = {"2 minutes", "3 minutes", "5 minutes", "10 minutes"}, default = 3},
  {id = "grey", label = "The picture turns dark red", default = true},
  {id = "police", label = "The police help", section = "Who helps", default = true, help = "An officer who sees you lying there stops the shooting, the stars go, and they call an ambulance."},
  {id = "passers", label = "Passers-by help", default = true, help = "Up to three people who see you come closer, and one of them phones."},
  {id = "press", label = "Passers-by give first aid", default = true, help = "In testing. Now and then one of them kneels down and presses on your wound, once: less good than an officer, and never at head and neck."},
  {id = "friends", label = "Whoever is with you helps", default = true, help = "In testing. A friend, your partner or your crew: they call the ambulance after a few seconds."},
  {id = "talk", label = "They talk to you", default = true, help = "In testing. Whoever stands beside you asks whether you hear them. Each answer gives you 20 seconds more, twice at the most."},
  {id = "account", label = "Bills may be paid from the account", section = "Money", default = false, help = "In testing. On: a bill your wallet does not hold is booked from your account. Off: you pay what the wallet has and the rest is written off, as it was. With Economy on the bill goes there either way."},
})
page:section("Keys")
page:key("giveup", "Hold to give up", "SPACE", function() end)
page:section("Try it")
page:action("Test: go down now", function()
  local ped = S.me()
  if down then return say("you are down already") end
  if not armed or armed ~= ped then return say("not now: " .. tostring(why or "a moment")) end
  local _, max = health(ped)
  setHealth(ped, floorOf(max))
  fall(ped, vh.ticks(), floorOf(max))
end)
page:help("You lie down where you stand, as after a hit. Nothing else happens to you, and you can give up or wait for help.")
page:action("Test: somebody calls an ambulance", function()
  if not down then return say("you are not down") end
  if down.called then return say("it has been called") end
  called(down, "passer-by", vh.ticks())
end)
page:action("Test: the real end", function()
  local ped = S.me()
  if down or armed == nil or armed ~= ped then return say("not now: " .. tostring(why or "you are down already")) end
  say("your health goes down step by step, then you lie on the ground for ten seconds and die")
  vh.after(0, function()                         -- how low may it go? The log says at which step the game itself ends it
    for _, share in ipairs({50, 40, 30, 20, 15, 11}) do
      if S.me() ~= ped or not S.alive(ped) or armed ~= ped or down then return log("the game ended it below the step before %d %%", share) end
      local _, max = health(ped)
      local to = math.floor(max * share / 100)
      last = nil
      setHealth(ped, to)
      vh.wait(700)
      log("measured: %d %% is health %d of %d, alive: %s, reads %d", share, to, max, tostring(S.alive(ped)), (health(ped)))
    end
    if S.me() ~= ped or not S.alive(ped) or armed ~= ped or down then return end
    local _, max = health(ped)
    fall(ped, vh.ticks(), floorOf(max))
    if down then down.left = 10000 end
  end)
end)
page:help("You really die at the end, as in the game: the death screen, the hospital and what the other mods do after it.")
page:info("In testing. A very heavy hit can still kill at once. Body armour may last longer than usual. In a car you stay in your seat.")
