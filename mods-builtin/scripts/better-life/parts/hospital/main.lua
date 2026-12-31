-- Hospital: an ambulance with a driver and two medics comes to you or to somebody hurt, looks after them and takes them to the nearest
-- hospital. There a doctor treats you in steps you choose. You may also drive somebody there yourself.
--   ambulance     crew.lua. When none can come (no road, experimental spawning off) you are asked whether you want to be brought there in the dark
--   hospitals     hospitals.txt: twelve, on the map (Injuries marks the same ones: then its markers are enough). By day a patient stands
--                 outside while you are near, and the doctor when there is no way in. The place is worked out at the road in front of the building and kept in the store
--   treatment     examination, treatment, what you take home: three questions, each can be left. What was done is on the bill, nothing else
--   going inside  hall.lua and inside.lua: the ambulance and the way in the dark end in the hall, and the doctor sees you there; at the entrance
--                 one key takes you in. Two of the twelve have rooms we stood in (Vice City Hospital is open, you simply walk into it; St.
--                 Vitus is locked). The other ten have none in the game: they borrow the hall of St. Vitus, and you come out where you went in. In the
--                 hall others wait before you: wait your turn, or pay to be seen at once. No room, or its switch off: the doctor outside
--   after dying   its own switch, on: only after the game has brought you back by itself. It says so at once ("waking"), and Injuries then does
--                 not bring you to its clinic as well; the bill of Injuries stays the only one
-- Who pays: "hospital_ask" of Injuries: the treatment ends with "hospital_state" treated and its cost, Injuries heals the wounds and sends the
-- bill. Everybody else, and this page: the hospital sends its bill itself, and "treated" says so with billed = true. Never both.
-- Lying on the ground (part Bleeding out, "hospital_ask" with lying = true): nobody is asked anything, the medics lift you in. Two more states
-- then: "lifting" and "dark". "hospital_stop" {id}: the ambulance turns back.
-- Events: hears "hospital_ask" {id, from, who = "player"/"person", ped, hurt, at, lying, incident}, "incident_state", "economy", "wounds", "aid", "custody", "hospital_bill",
-- "offence" (hall.lua), "service_ask" (whose accident it was), "crew_list" (who of your crew lies here); sends "crew_ask",
-- "hospital_state" {id, state, place, cost, who, billed, care}, "bill", "ambulance" (Injuries dresses the wounds), "medicine", "slept", "calm",
-- "aid_line" (line.lua), "sick_note", "medicine_plan" (after.lua), "deed", "news", "guide_to", "aid_taken", "hospital_bill", "places", "docs", "contacts", "web_site".
-- HEADINGS: the game's are radians, vh.road_near gives degrees.
local ID = "hospital"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local function n(name, ...) return vh.native(name, ...) end
local function log(text) vh.log("hospital: " .. text) end
local function say(text) vh.notify("Hospital: " .. text) end
local crews = load(vh.read_file("crew.lua"), "=crew")()(vh, {n = n, log = log, S = S})
local whose = load(vh.read_file("whose.lua"), "=whose")()(vh)
local W = load(vh.read_file("window.lua"), "=window")()(vh)
local questions = load(vh.read_file("doctor.lua"), "=doctor")()(vh)
local cfg = setmetatable({}, {__index = {things = false, real = true, others = true, offer = true, people = true, marks = true, inside = true, wake = true, line = true, way = true, after = true, account = false}})
local more = {}                                  -- the files of its own subjects, loaded before hall.lua: line.lua (the emergency line), way.lua (what the visit is made of), after.lua (note, tablets, cast, blood), scene.lua (at a scene of the city)

local CARS = {{"ambulance", 0x7F996E99}, {"ambulance2", 0xFA358EC9}}      -- with their looks, as City services has them
local MEDICS = {"s_m_x_aa_emt_00", "s_f_x_aa_emt_00", "s_m_x_aa_medicalstaff_00"}
local DOCTORS = {{"s_m_x_aa_medicalstaff_00", "s_f_x_aa_medicalstaff_00", "s_m_x_aa_emt_00"}, {"s_f_x_aa_medicalstaff_00", "s_m_x_aa_medicalstaff_00", "s_f_x_aa_emt_00"}}
local PATIENTS = {{"a_m_x_aa_hospitalpatients_mixed_mixed_mid_00", "a_m_y_aa_genpop_casual_mixed_mid_00"}, {"a_f_x_aa_hospitalpatients_mixed_mixed_mid_00", "a_m_y_aa_genpop_casual_mixed_mid_00"}}
local NAMES = {"Alex", "Sam", "Jordan", "Robin", "Casey", "Morgan", "Riley", "Jamie", "Taylor", "Drew"}
local SURNAMES = {"Alvarez", "Bennett", "Castillo", "Dubois", "Ortega", "Reyes", "Whitfield"}
local PRICES = {aid = 90, ride = 130, look = 60, xray = 190, dress = 120, full = 380, night = 900, medicine = 35, room = 300, rest = 60, turn = 80, amends = 150, flowers = 80}      -- before Economy's level of prices
local BACK_FAR = 250                             -- metres from where you were to the hospital: from there on the way back is offered
local CARE_TIME, NEAR_DOOR = 8, 3.0              -- seconds the medics need; metres from the doctor for the prompt
local START_MOST, STAND_MOST, NO_NEARER, RIDE_MOST = 20000, 90000, 240000, 900000      -- the ride: ms until something is wrong

-- ---------------------------------------------------------------------------------------------------- small things
local function me() return S.me() end
local function carOf(p) return S.car(p) end
local function speed(e) return n("ENTITY::GET_ENTITY_SPEED", e) or 0 end
local function mission() return vh.has("mission") and vh.mission() == true end
local function runs(part) return vh.better ~= nil and vh.better.running(part) == true end
local function stars() local p = me() return p and (n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0) or 0 end
local function price(k) return S.cost(math.floor(PRICES[k] * (more.way and more.way.dearer and more.way.dearer(k) or 1))) end
local function life(p)
  return n("ENTITY::GET_ENTITY_HEALTH", p) or 0, math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) or 1)
end
local function healTo(p, share)                  -- never down
  local h, max = life(p)
  local to = math.floor(max * share)
  if to > h then n("ENTITY::SET_ENTITY_HEALTH", p, to, nil, false, false) end
end
local function distText(d)
  if vh.has("units") and vh.units() == "imperial" then return d < 320 and string.format("%d yd", d * 1.0936 // 1) or string.format("%.1f mi", d / 1609.344) end
  return d < 1000 and string.format("%d m", d // 1) or string.format("%.1f km", d / 1000)
end
local function clock() return (n("CLOCK::GET_CLOCK_HOURS") or 0) * 60 + (n("CLOCK::GET_CLOCK_MINUTES") or 0) end
local function hhmm(m) m = m % 1440 return string.format("%02d:%02d", m // 60, m % 60) end
local function passTime(minutes)                 -- by whole minutes, over midnight as well (as in Home and sleep)
  local want = (clock() + minutes) % 1440
  n("CLOCK::ADD_TO_CLOCK_TIME", minutes // 60, minutes % 60, 0)
  local off = (clock() - want) % 1440
  if off > 3 and off < 1437 then n("CLOCK::SET_CLOCK_TIME", want // 60, want % 60, 0, false) end
end
local wounds, woundsAt, woundKind = 0, -99999, nil               -- as Injuries counts them
vh.on("wounds", function(_, v)
  wounds, woundsAt = type(v) == "table" and tonumber(v.count) or 0, vh.ticks()
  woundKind = wounds > 0 and type(v.kind) == "string" and v.kind ~= "" and v.kind or nil
end)
local function woundCount() return vh.ticks() - woundsAt < 8000 and wounds or 0 end
local economyAt = -99999
vh.on("economy", function() economyAt = vh.ticks() end)
local function hasEconomy() return vh.ticks() - economyAt < 10000 end
local function hurtOf(p) local h, max = life(p) return math.max(0, math.min(100, math.floor(100 - h / max * 100 + 0.5))) end
local function lying(p) return n("PED::IS_PED_RAGDOLL", p) == true or n("TASK::IS_PED_IN_WRITHE", p) == true end

-- ---------------------------------------------------------------------------------------------------- the hospitals
local HOSPITALS, BY = {}, {}
for line in (vh.read_file("hospitals.txt") or ""):gmatch("[^\r\n]+") do
  local id, name, x, y, z = line:match("^([a-z]+)|([^|]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)")
  if id then
    local h = {id = id, name = name, x = tonumber(x), y = tonumber(y), z = tonumber(z)}
    h.doctor = "Dr. " .. SURNAMES[#HOSPITALS % #SURNAMES + 1]
    HOSPITALS[#HOSPITALS + 1] = h
    BY[id] = h
  end
end
-- The doors, reckoned from the map (doors.txt): the door itself and the place two metres before it. h: the way out of it.
for line in (vh.read_file("doors.txt") or ""):gmatch("[^\r\n]+") do
  local id, dx, dy, x, y, z = line:match("^([a-z]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)")
  if id and BY[id] then
    local s = {x = tonumber(x), y = tonumber(y), z = tonumber(z), dx = tonumber(dx), dy = tonumber(dy)}
    s.h = math.atan(s.dx - s.x, s.y - s.dy)
    BY[id].door = s
  end
end
-- Two places at each house. The door: on foot, in the dark, on the map. The edge of the road (spots): where the ambulance and your own car
-- stop and the doctor comes out to them, and the entrance of a house without a known door.
local spots = vh.store.get("spots_5", {})          -- id -> {x, y, z, h}: the edge of the road, once the game knew the road there
if type(spots) ~= "table" then spots = {} end
-- Beside the road, on the side of the building, and 8 m along it, clear of the marker of Injuries at the same place. Its edge is looked for.
-- A road far from the house is only taken for now, while the nearer ones are not loaded (far: when to look again; tries). On 2026-12-25 one
-- clinic got its place on the motorway, 131 m away, and would have kept it.
local FAR = 70
local function kerb(h, z)
  local old = spots[h.id]
  if old and not (old.far and vh.ticks() >= old.far) then return old end
  local r, way = crews.road({x = h.x, y = h.y, z = z or h.z}, 150)
  if not r then                                  -- a big house: from its sides as well, and the nearest road of them counts
    local best
    for _, o in ipairs({{70, 0}, {-70, 0}, {0, 70}, {0, -70}}) do
      local q, w = crews.road({x = h.x + o[1], y = h.y + o[2], z = z or h.z}, 150)
      if q and S.far(q, h) < 150 and (not best or S.far(q, h) < best) then r, way, best = q, w, S.far(q, h) end
    end
  end
  if not r then return old end
  local d = S.far(r, h)
  if d < 1 then return old end
  local x, y = math.sin(way) * 8, -math.cos(way) * 8
  local s, off = S.beside({x = r.x + x, y = r.y + y, z = r.z}, {x = h.x + x, y = h.y + y}, math.deg(way), 7)
  for _ = 1, 4 do                                -- not on top of a parked car: three metres on
    local taken
    for _, v in ipairs(vh.nearby_vehicles(120, 32)) do taken = taken or S.there(v) and S.far(S.pos(v), s) < 3 end
    if not taken then break end
    s.x, s.y = s.x + x / 8 * 3, s.y + y / 8 * 3
  end
  s.h = math.atan(h.x - r.x, r.y - h.y)          -- looking at the road
  s.tries = d > FAR and (old and old.tries or 0) + 1 or nil
  s.far = s.tries and s.tries < 10 and vh.ticks() + 1000 or nil
  spots[h.id] = s
  if s.far then if old then return s end
  else
    local sure = {}
    for id, v in pairs(spots) do if not v.far then sure[id] = v end end
    vh.store.set("spots_5", sure)
  end
  log(string.format("%s: the edge of the road is taken to be at %.1f, %.1f, %.1f, %.1f m beside the middle of it, %.0f m from the building", h.name, s.x, s.y, s.z, off, S.far(s, h)))
  return s
end
local function entrance(h, z) return h.door or kerb(h, z) end
local function place(h, road) return road and spots[h.id] or h.door or spots[h.id] or h end      -- what is known now, without asking the game
local function before(s, up)                     -- in front of the doctor who stands there. Before a door is a roof, and its ground is measured; the lawn beside a road may be higher than the road (Dalton Island)
  local d = s.dx and 1.3 or 2
  return {x = s.x - math.sin(s.h) * d, y = s.y + math.cos(s.h) * d, z = s.z + (s.dx and 1.15 or up), h = s.h}
end
local function nearest(p)                        -- -> hospital, metres
  local best, bestD
  for _, h in ipairs(HOSPITALS) do
    local d = S.far(p, place(h))
    if not bestD or d < bestD then best, bestD = h, d end
  end
  return best, bestD
end
local function lead(h, road)                       -- Map markers draws the arrow; the ground there is not known before you are close
  local s = place(h, road)
  vh.emit("guide_to", {name = h.name, x = s.x, y = s.y, z = s.z, from = "Hospital", kind = "hospital"})
  say("follow the arrow to " .. h.name .. (runs("map-markers") and "" or ". The arrow needs the part Map markers; the red markers on the map show the way as well"))
end
local marks, tries = {}, 0
local function showAll(want)                       -- one marker a call: right after a load the game refuses some
  for _, h in ipairs(HOSPITALS) do
    if marks[h.id] and not want then
      vh.marker_remove(marks[h.id])
      marks[h.id] = nil
    elseif want and not marks[h.id] then
      if tries >= 60 then return end
      tries = tries + 1
      local s = place(h)
      local m = vh.marker_add({x = s.x, y = s.y, z = s.z}, "objective")
      if m then
        vh.marker_colour(m, "red")
        vh.marker_name(m, h.name)
        if vh.has("marker_sprite") then pcall(vh.marker_sprite, m, "BLIP_MISSION_AMBULANCE") end      -- the game has none for a hospital
        marks[h.id] = m
      end
      return
    end
  end
end

-- ---------------------------------------------------------------------------------------------------- what is kept
local helped = vh.store.get("helped", {})        -- people you brought: up to five {key, name, id, day, seen}
if type(helped) ~= "table" then helped = {} end
local started, report, checkup                   -- Jason's and Lucia's are not the same (whose.lua)
local OWN = {started = true, report = true, checkup = true}
local function keep(key, v) if OWN[key] then whose.set(key, v) else vh.store.set(key, v) end return v end
local function mine()
  started = whose.get("started")                 -- a treatment you left in the middle: {day, exam, hurt}
  report = whose.get("report")                   -- the last one: {place, day, text, sum, rows}
  checkup = whose.get("checkup")                 -- {id, day, hour}
end
mine()
local count = vh.store.get("count", 0)
local function since(day, most)                  -- "most" days ago at the most; an older save does not know what lies ahead of it
  local d = S.day() - (tonumber(day) or -99)
  return d >= 0 and d <= most
end
local function halfDone() return started ~= nil and since(started.day, 2) end
local function tellCheckup()
  local h = checkup and BY[checkup.id]
  if h then S.date("checkup", "Check-up: " .. h.name, checkup.day, checkup.hour or 10, place(h)) end
end
vh.on("date_ask", tellCheckup)
whose.turn(function() S.undate("checkup") mine() tellCheckup() end)
local function anOlderSave()                     -- what was agreed after it did not happen
  if checkup and (tonumber(checkup.day) or 0) - S.day() > 2 then checkup = keep("checkup", nil) S.undate("checkup") end
  if started and not halfDone() then started = keep("started", nil) end
end

-- Money: a bill to Economy, where a health insurance pays its part. Without it bills.lua takes it from the wallet, else from the account;
-- only when neither holds the sum what is in the wallet is taken and the rest is written off. A payment the game refuses waits and is tried again.
local bills = load(vh.read_file("bills.lua"), "=bills")()(vh, ID, {economy = hasEconomy, kind = "medical", minute = S.minute, account = function() return cfg.account == true end, whose = whose})
local function charge(from, what, sum)           -- -> what to say about it
  sum = math.floor(math.min(sum, 20000))
  if sum < 1 then return "Nothing to pay." end
  log(from .. ": " .. what .. ", $" .. sum)
  return bills.say(bills.charge(from, what, sum))
end

-- ---------------------------------------------------------------------------------------------------- one case at a time
-- case: {id, who = "player"/"person", ped, hurt, h = hospital, keep = Injuries heals and pays, state, unit, items = {{what, sum}}, v = visit}
--   coming > care > choice > boarding > riding > there > visit        dark: on the way without a ride; car: in your own car
local case, last, outside = nil, "nothing yet", nil
local visit, arrive, travel, finish, doctor, hall      -- further down
local handed = {}                                -- people on their way in with the doctor
local custodyAt                                  -- when Prison last said that you serve a sentence
local arrestAt = -1e9                            -- when somebody last said that you are being arrested
local function tell(c, state, cost, care)          -- care: "dress", "full" or "night"; Injuries heals everything only for the last two
  c.said = state
  vh.emit("hospital_state", {id = c.id, state = state, who = c.who, place = c.h and c.h.name, cost = cost, billed = cost and not c.keep or nil, care = care})
end
local function victim(c) if c.who == "player" then return me() end return c.ped end
local function closePanels(c)
  for _, k in ipairs({"panel", "prompt"}) do if c[k] then W.close(c[k]) c[k] = nil end end
end
local function add(c, what, sum) c.items[#c.items + 1] = {what, sum} end
local function sumOf(c) local s = 0 for _, i in ipairs(c.items) do s = s + i[2] end return s end
local function crewCount(on) vh.emit("stage_people", {from = ID .. "-crew", n = on and 3 or 0}) end      -- the medics count for all mods
-- A person of the street gets their own life back. now: at once, for nobody sees it.
local function letGo(c, now)
  local p = c.ped
  if c.who ~= "person" or not p or not S.alive(p) or c.free then return end
  c.free = true
  if carOf(p) then n(now and "PED::_WARP_PED_OUT_OF_VEHICLE" or "TASK::TASK_LEAVE_ANY_VEHICLE", p, table.unpack(now and {} or {0, 0})) end
  local function walk()
    if not S.alive(p) then return end
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
    n("PED::SET_PED_KEEP_TASK", p, false)
    n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0)
  end
  if now then walk() else vh.after(2500, walk) end
end
local function bright(c)                         -- on every way out: nobody stays in the dark or cannot move
  if c.waits then if S.there(c.waits) then n("ENTITY::FREEZE_ENTITY_POSITION", c.waits, false) end c.waits = nil end
  if c.frozen then if S.there(c.frozen) then n("ENTITY::FREEZE_ENTITY_POSITION", c.frozen, false) end c.frozen = nil end
  if c.dark then vh.dim(0, 600) c.dark = nil end
end
-- You leave the ambulance: it stops first, and drives on only when you are out (on 2026-12-24 somebody fell out of the moving one).
local leaving                                    -- the ambulance you are getting out of: the part may stop in the middle of it
-- Whoever gets up from a seat in the back may only stand in the box of the ambulance: the game says "in no vehicle", and the doors are shut
-- (seen on 2026-12-25: two minutes later they still stood in it)
local function boxed(p, car)
  if not p or not car or not S.there(car) or carOf(p) then return false end
  local o = n("ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS", car, S.pos(p))
  return type(o) == "table" and math.abs(o.x) < 1.2 and math.abs(o.y) < 4.2 and o.z > -1 and o.z < 2.2
end
local function handOut(p, car)                   -- beside it, on the side of the kerb
  local to = n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", car, {x = 2.4, y = -1.0, z = 0.3})
  if type(to) ~= "table" then return end
  local way = n("ENTITY::GET_ENTITY_HEADING", p)  -- setting somebody down seems to turn them to the north
  n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", p, to, false, false, false, 0.0)
  if type(way) == "number" then n("ENTITY::SET_ENTITY_HEADING", p, way) end
  n("PHYSICS::ACTIVATE_PHYSICS", p) n("ENTITY::SET_ENTITY_VELOCITY", p, {x = 0.0, y = 0.0, z = -0.5})
  log("you still stood in the ambulance: set down beside it")
end
local function outAtOnce(u)                      -- the part stops: nobody would finish what setDown began
  local p = me()
  if p and u and u.car and S.there(u.car) and carOf(p) == u.car then u.kept = true n("PED::_WARP_PED_OUT_OF_VEHICLE", p) end
  if u and boxed(p, u.car) then handOut(p, u.car) end
end
local function setDown(u, text)
  leaving = u
  vh.after(0, function()
    local t0 = vh.ticks()
    local function sits() local p = me() return u.state ~= "gone" and S.there(u.car) and p and S.alive(p) and carOf(p) == u.car and p or nil end
    while sits() and speed(u.car) > 0.6 and vh.ticks() - t0 < 9000 do crews.halt(u) vh.wait(200) end
    local p = sits()
    if p then crews.halt(u) n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0) end
    local t1 = vh.ticks()
    while sits() and vh.ticks() - t1 < 6000 do vh.wait(200) end
    p = sits()
    if p then n("PED::_WARP_PED_OUT_OF_VEHICLE", p) end
    local t2 = vh.ticks()
    while u.state ~= "gone" and boxed(me(), u.car) and vh.ticks() - t2 < 2500 do vh.wait(200) end      -- time to climb out by themselves
    if leaving == u then
      leaving = nil
      if boxed(me(), u.car) then handOut(me(), u.car) vh.wait(200) end
    end
    if u.state ~= "gone" then vh.wait(800) crews.over(u, text) end
  end)
end
-- The car you left where they picked you up: held for as long as you are away, or the game clears it off the street. One at a time.
local parked                                     -- {e, at, ours, since}
local function freeCar(why)
  local k = parked
  parked = nil
  if not k then return end
  if not S.there(k.e) then return log("your car where they picked you up: gone (" .. why .. ")") end
  n("ENTITY::FREEZE_ENTITY_POSITION", k.e, false)
  if k.ours then vh.release(k.e) end
  log(string.format("your car where they picked you up: still there, moved %.1f m (%s)", S.far(S.pos(k.e), k.at), why))
end
-- The game does not clear it off the street: true when it is ours to give back, false when another mod, a part of ours or a mission holds it.
local function hold(e)
  if vh.has("adopt") then return vh.adopt(e) == true end
  if n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", e) == true then return false end      -- a menu from before 2026-12-26
  n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", e, true, true)
  return true
end
local function leaveCar(c)                       -- as you are driven off
  if parked or not c.from or S.far(c.from, c.h) < BACK_FAR then return end
  local e = n("PLAYER::GET_PLAYERS_LAST_VEHICLE")
  if not e or e == 0 or not S.there(e) or c.unit and c.unit.car == e then return end
  local at = S.pos(e)
  if S.far(at, c.from) > 60 or speed(e) > 1 or not n("VEHICLE::IS_VEHICLE_SEAT_FREE", e, -1) then return end
  c.left = true
  parked = {e = e, at = at, since = vh.ticks(), ours = hold(e)}
  n("ENTITY::FREEZE_ENTITY_POSITION", e, true)      -- the ground under it goes when you do
end
local back                                       -- the way back, offered once you stand outside: {x, y, z, h, at, tries}
-- The end of a case. o.load: the game was loaded, so nothing is moved or paid; o.now: the mod stops.
function finish(c, text, o)
  if case ~= c then return end
  o = o or {}
  case = nil
  more.line.close(c)
  closePanels(c)
  questions.close()
  vh.task_line("hospital")
  vh.emit("guide_off", {from = "Hospital"})
  if c.mark then vh.marker_remove(c.mark) c.mark = nil end
  bright(c)
  crews.unboard()
  local p, u = me(), c.unit
  c.unit = nil
  if c.from and c.came and not o.load and not o.now and S.far(c.from, c.h) >= BACK_FAR then back = {x = c.from.x, y = c.from.y, z = c.from.z, h = c.h, at = vh.ticks(), tries = 0} end
  if c.left and not back and not o.load then freeCar("you were not taken away") end
  local out = false                              -- the ambulance waits until you are out
  if not o.load then
    if p and u and u.car and S.there(u.car) and carOf(p) == u.car then
      if o.now then outAtOnce(u) else out = true setDown(u, text or "done") end
    end
    letGo(c, o.now)
    if #c.items > 0 and not c.paid then
      c.paid = true
      local sum = sumOf(c)
      local how = charge(c.h.name, c.items[1][1] .. (#c.items > 1 and " and more" or ""), sum)
      local lines = {}
      for i, l in ipairs(c.items) do lines[i] = {l[1]:gsub("^%l", string.upper), "$" .. l[2]} end
      local function note() vh.note{kind = "receipt", title = c.h.name, text = how, amount = "$" .. sum} end
      if c.who == "player" and c.state == "visit" and not o.now then W.paper{title = c.h.name, sub = "Your bill", icon = "heart", lines = lines, total = "$" .. sum, text = how, instead = note} else note() end
    end
  end
  if u and not out then crews.over(u, text or "done") end
  crewCount(false)
  if not c.quiet then tell(c, "over") end
  last = text or last
  log("over in state " .. tostring(c.state) .. ": " .. tostring(text or "done"))
  if text and not o.silent then say(text) end
end
-- They died in your hands or on the way. The hospital writes to you the next day, for somebody has asked who was with them.
local beyond = {list = vh.store.get("lost", {})}
if type(beyond.list) ~= "table" then beyond.list = {} end
function beyond.note(c)
  if not S.there(c.ped) then log("who was hurt is not there any more: the medics go home") return finish(c) end      -- the game took them away: nobody died, and nobody writes to you
  local id = beyond.list[1] and (tonumber(beyond.list[1].no) or 0) + 1 or 1
  table.insert(beyond.list, 1, {no = id, name = NAMES[(count + id * 3) % #NAMES + 1], place = c.h.name, day = S.day(), accident = c.accident})
  while #beyond.list > 4 do table.remove(beyond.list) end
  keep("lost", beyond.list)
  S.news("Somebody hurt could not be saved, " .. c.h.name .. " says", {kind = "people"})
  finish(c, "they are beyond help. You did what you could")
end
function beyond.write()                            -- once a second: the letter, from ten in the morning of the next day
  for _, q in ipairs(beyond.list) do
    if not q.sent and S.day() > (tonumber(q.day) or 0) and S.hour() >= 10 then
      q.sent = true
      keep("lost", beyond.list)
      return vh.emit("mail", {from = ID, id = "lost:" .. q.no, sender = q.place, subject = "news of " .. q.name,
        text = q.accident and "You called for help after the accident. " .. q.name .. " did not live. The family knows that you stayed until somebody came."
          or q.name .. " did not live. The family asks who was there at the end, and wants to thank you. They were not alone.",
        replies = {{id = "words", text = "Write a few words to the family"}, {id = "flowers", text = "Send flowers, $" .. price("flowers")}}})
    end
  end
end
vh.on("mail_reply", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  for _, q in ipairs(beyond.list) do
    if v.id == "lost:" .. tostring(q.no) and not q.answer then
      q.answer = v.reply
      keep("lost", beyond.list)
      if v.reply == "flowers" then
        vh.note{kind = "receipt", title = "Flowers for " .. q.name, text = charge(q.place, "flowers for " .. q.name, price("flowers")), amount = "$" .. price("flowers")}
        S.deed("made good", {points = 2, seen = "witness"})
      else S.deed("visit", {points = 1, seen = "witness"}) end
      vh.emit("calm", {by = 0.15})
      return log("the family of " .. q.name .. ": " .. tostring(v.reply))
    end
  end
end)
local function onlyMine(c, fn) return function(...) if case == c then return fn(...) end end end
-- A question of the case. When another panel is in the way it is asked again a moment later, and given up after half a minute.
local EXAM = {look = "a quick look", xray = "an X-ray"}
local function patient(c)                        -- on the window beside it: what is known about you, and what it costs so far
  local out, v = {}, c.v or {}
  if c.who ~= "player" then return out end
  local ped = me()
  if ped then local hurt = hurtOf(ped) out[1] = {kind = "bar", text = "Your health", value = 1 - hurt / 100, tone = hurt >= 60 and "bad" or hurt >= 30 and "warn" or nil} end
  if woundCount() > 0 then out[#out + 1] = {"Wounds", woundCount()} end
  if v.exam then out[#out + 1] = {"Examined", EXAM[v.exam] or v.exam} end
  local sum = sumOf(c)
  if sum > 0 then
    out[#out + 1] = {kind = "section", text = "The bill so far"}
    for _, i in ipairs(c.items) do out[#out + 1] = {i[1], "$" .. i[2]} end
    if #c.items > 1 then out[#out + 1] = {"Together", "$" .. sum} end
  end
  return out
end
local function ask(c, o, fn, tried)
  o.on_answer = onlyMine(c, function(id, why) c.panel = nil fn(id, why) end)
  o.window = {look = "counter", icon = "heart", facts = function() return patient(c) end}
  c.panel = W.decide(o)
  if c.panel then return end
  if (tried or 0) >= 15 then return fn(nil, "unseen") end
  vh.after(2000, onlyMine(c, function() ask(c, o, fn, (tried or 0) + 1) end))
end

-- ---------------------------------------------------------------------------------------------------- the way without a ride
local function put(e, p, way)                    -- p: where they stand, not where the ground is
  n("STREAMING::REQUEST_COLLISION_AT_COORD", {x = p.x, y = p.y, z = p.z})
  n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", e, {x = p.x, y = p.y, z = p.z}, false, false, false, 0.0)
  if way then n("ENTITY::SET_ENTITY_HEADING", e, way) end
end
local function ground(e, on, most)                -- until the ground is there
  for i = 1, most or 40 do
    if not on(200) then return false end
    if i > 2 and n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", e) then break end
  end
  return true
end
local function keepDark(on, caption)             -- the darkness lifts by itself 30 s after it was last asked for
  local at = vh.ticks()
  return function(ms)
    if vh.ticks() - at > 8000 then at = vh.ticks() vh.dim(1, 0, caption) end
    return on(ms)
  end
end
function travel(c, minutes, done)                -- in the dark to the entrance; done(ok) while it is still dark
  c.state, c.since, c.dark = "dark", vh.ticks(), true
  if c.lying then tell(c, "dark") end
  closePanels(c)
  vh.task_line("hospital")
  leaveCar(c)
  vh.after(0, function()
    local ped = me()
    if case ~= c or not ped then return end
    local was = S.pos(ped)
    local function on(ms) vh.wait(ms) return case == c and me() == ped and S.alive(ped) end
    vh.dim(1, 700, "On the way: " .. c.h.name)
    if not on(900) then return end
    if carOf(ped) then
      n("PED::_WARP_PED_OUT_OF_VEHICLE", ped)
      if not on(150) then return end
    end
    c.frozen = ped
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
    letGo(c, true)
    local u = c.unit
    c.unit = nil
    if u then crews.over(u, "you are brought there") end
    local s = place(c.h)
    c.kerb = nil
    if s == c.h then s = nil end
    put(ped, s and {x = s.x, y = s.y, z = s.z + 1.0} or {x = c.h.x, y = c.h.y, z = c.h.z + 1.0}, s and s.h)
    if not ground(ped, on) then return end
    for _ = 1, 20 do                             -- far away the game does not know the roads there, and after a jump not at once (2026-12-25)
      s = entrance(c.h)
      if s and not s.far then break end
      if not on(600) then return end
    end
    if s then
      for _ = 1, 2 do
        put(ped, before(s, 2.4), s.h + math.pi)      -- in front of the doctor
        if not ground(ped, on) then return end
      end
      if minutes > 0 then passTime(minutes) end
    else
      log("no road is known at " .. c.h.name .. ": back where you were")
      put(ped, was)
      if not ground(ped, on) then return end
    end
    if s and c.who == "player" then              -- on into the hall, where one is known; else you stand at the entrance already
      c.tried = true
      local _, why = hall.bring(c.h, ped, keepDark(on, c.h.name), c.lying or c.woke)
      if why == "stopped" or case ~= c then return end
      more.guards.place(ped, keepDark(on, c.h.name))      -- the police still want you: they stand behind you
      if case ~= c then return end
    end
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, false)
    c.frozen = nil
    vh.dim(1, 0, c.h.name)                       -- the darkness lifts by itself 30 s after it was last asked for
    done(s ~= nil)
    if not on(700) then return end
    bright(c)
  end)
end
local function minutesTo(c) local p = me() return p and math.floor(math.max(4, math.min(60, S.far(S.pos(p), c.h) / 300))) or 5 end
local function bring(c)                          -- the short way, chosen by the player
  travel(c, minutesTo(c), function(ok)
    if not ok then return finish(c, "no way there was found. You are where you were, nothing to pay for the way") end
    if c.who == "player" then add(c, "ambulance", price("ride")) end
    arrive(c, "in the dark")
  end)
end

-- ---------------------------------------------------------------------------------------------------- somebody you helped
local accident                                   -- {x, y, at}: City traffic has asked City services for an ambulance, which may hand it on to us
vh.on("service_ask", function(_, v)
  if type(v) == "table" and v.from == "City traffic" and v.kind == "ambulance" and type(v.at) == "table" and tonumber(v.at.x) and tonumber(v.at.y) then accident = {x = tonumber(v.at.x), y = tonumber(v.at.y), at = vh.ticks()} end
end)
local function byAccident(o)                     -- hurt in an accident with you
  return o.who == "person" and (o.from == "city-traffic" or o.from == "city-services" and accident ~= nil and vh.ticks() - accident.at < 30000 and S.far(accident, S.pos(o.ped)) < 12) or nil
end
local function remember(c)
  if not c.ped or not S.there(c.ped) then return end
  local name = NAMES[(count + #helped) % #NAMES + 1]
  table.insert(helped, 1, {key = S.keep(c.ped), name = name, id = c.h.id, day = S.day(), accident = c.accident})
  while #helped > 5 do table.remove(helped) end
  keep("helped", helped)
  vh.emit("known_add", {from = ID, who = tostring(c.ped), name = name, model = helped[1].key, note = "you got them to a hospital"})
  return name
end
local function rescued(c)                        -- they are in good hands: what the city hears of it, and what is said
  if c.rescue then return end
  c.rescue = true
  local name = remember(c) or "The patient"
  S.deed("rescue", {points = 4, seen = "witness", who = tostring(c.ped)})
  S.news("Somebody hurt was brought to " .. c.h.name .. " in time", {kind = "people"})
  count = keep("count", count + 1)
  return name
end
-- Somebody of your crew who fell lies here for a game day (mod Crew says so): in the halls you can see them, once.
local crew, crewSeen, crewAsked = {}, vh.store.get("crew_seen", {}), -1e9
if type(crewSeen) ~= "table" then crewSeen = {} end
vh.on("crew_list", function(_, v)
  crew = {}
  for _, m in ipairs(type(v) == "table" and type(v.members) == "table" and v.members or {}) do
    local key = type(m) == "table" and m.away == true and type(m.name) == "string" and math.tointeger(tonumber(m.model))
    if key then crew[#crew + 1] = {key = key, name = m.name:sub(1, 30), crew = true} end
  end
end)
local function askCrew(now) if now - crewAsked > 20000 then crewAsked = now vh.emit("crew_ask", {}) end end
local function visitor(h, inside)                -- who of them is still here: the same day and three more
  for _, q in ipairs(helped) do if q.id == h.id and since(q.day, 3) and not q.seen then return q end end
  for _, q in ipairs(inside and crew or {}) do if not since(crewSeen[q.name], 1) then return q end end
end
local function seeVisitor(h, q, ped)
  if q.seen or q.crew and since(crewSeen[q.name], 1) then return say("they need their rest now") end
  local text, options = "You came! They say I will be out in a few days. Without you I would still be lying there.", {{id = "glad", text = "I am glad you are better."}, {id = "care", text = "Look after yourself."}}
  if q.crew then text, options = "Look who is here. They let me go tomorrow.", {{id = "place", text = "Your place is kept."}, {id = "time", text = "Take your time."}}
  elseif q.accident then
    text, options = "You are the one from the accident. I did not think you would come.", {{id = "sorry", text = "I am sorry. How are you?"}, {id = "pay", text = "Let me pay for your days here.", right = "$" .. price("amends")}}
  end
  local shown = vh.talk{name = q.name, ped = ped, text = text, level = 4, seconds = 30, options = options,
    on_answer = function(id)
      if id == "pay" then
        vh.note{kind = "receipt", title = h.name, text = charge(h.name, "the stay of " .. q.name, price("amends")), amount = "$" .. price("amends")}
        S.deed("made good", {points = 3, seen = "witness"})
      elseif not q.crew then S.deed("visit", {points = 1, seen = "witness"}) end
      vh.emit("calm", {by = id == "pay" and 0.25 or 0.15})
      log("visited " .. q.name .. " at " .. h.name .. ": " .. tostring(id))
    end}
  if not shown then return say("not now") end
  if q.crew then
    for name, day in pairs(crewSeen) do if not since(day, 1) then crewSeen[name] = nil end end
    crewSeen[q.name] = S.day()
    vh.store.set("crew_seen", crewSeen)
  else
    q.seen = true
    keep("helped", helped)
  end
end

-- ---------------------------------------------------------------------------------------------------- the ambulance
local function lineOf(c, mid, right, more)
  local l = more or {}
  l.left, l.mid, l.right = c.who == "player" and "Ambulance" or "Ambulance for somebody hurt", mid, right
  vh.task_line("hospital", l)
end
local function noWay(c, why)                     -- it did not come: the asker's own way, or the short one
  log("no ambulance: " .. tostring(why))
  c.unit = nil
  more.line.close(c)
  if c.lying then return bring(c) end            -- nobody is asked who lies on the ground
  if c.who == "person" then return finish(c, "no ambulance gets through. You can still take them in your own car") end
  c.state = "choice"
  ask(c, {title = "No ambulance gets through", text = "Shall somebody else bring you to " .. c.h.name .. "?", note = "The picture goes dark for a moment, and you are there.", seconds = 60,
    options = {{id = "go", text = "Bring me there", right = "$" .. price("ride")}, {id = "stay", text = "I stay here"}}, confirm = "Choose", cancel = "Not now"},
    function(id) if id == "go" then bring(c) else finish(c, "nobody came. Nothing to pay") end end)
end
local function askWay(c, u)                      -- how to go on, once the medics are done
  local d = distText(S.far(S.pos(me()), c.h))
  local seat = crews.seat(u, 0)
  local options
  if c.who == "player" then
    options = {{id = "ride", text = "Ride with them", right = d, why = not seat and "No seat is free in the back" or nil}, {id = "now", text = "Be there at once", right = "dark"}, {id = "stay", text = "Stay here", right = "$" .. price("aid")}}
  else
    options = {{id = "ride", text = "Ride with them", right = d, why = not seat and "No seat is free for you" or nil}, {id = "now", text = "Be there at once", right = "dark"}, {id = "alone", text = "They go without you"}}
  end
  ask(c, {title = c.h.name, text = c.who == "player" and "You are stable. A doctor should look at it." or "They are stable, and in the ambulance. Are you coming along?",
    note = c.who == "player" and "First aid and the ride: $" .. price("aid") + price("ride") .. ". " .. (hasEconomy() and "A health insurance pays its part." or (cfg.account and "What neither your wallet nor your account holds is written off." or "What your wallet does not have is written off.")) or "It costs you nothing.",
    options = options, confirm = "Choose", cancel = c.who == "player" and "Stay here" or "Without me", seconds = 45},
    function(id) c.way = id or (c.who == "player" and "stay" or "alone") end)
end
-- What the medics do at the place, four times a second.
local function work(c)
  return function(u, now, dt)
    if case ~= c then if more.scene.lingers(u, now) then return end return "home" end
    local p, ped = victim(c), me()
    if not p or not S.alive(p) or not ped then c.unit = nil if c.who == "person" then beyond.note(c) else finish(c) end return "home" end
    -- first the care
    if not c.cared then
      local lead = S.alive(u.crew[1]) and 1 or 2
      if not S.alive(u.crew[lead]) or S.far(S.pos(u.crew[lead]), S.pos(p)) > 7 then
        if c.knelt then for i = 1, #u.crew do crews.kneel(u, i) end end
        c.knelt, c.down = nil, nil
        return "again"
      end
      if c.state ~= "care" then
        c.state, c.care = "care", 0
        more.line.close(c)
        more.scene.begin(c)
        tell(c, "loading")
        if c.who == "person" then
          vh.emit("aid_taken", {who = tostring(p)})
          n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
        end
      end
      if not c.knelt then
        c.knelt = now
        crews.park(u)
        for i = 1, #u.crew do crews.face(u, i, p) end
      elseif not c.down and not carOf(p) then
        local all = true
        for i = 1, #u.crew do if not crews.tend(u, i, p, now) then all = false end end
        c.down = all
      end
      local moves = speed(p) > 1.5 and not lying(p)
      if moves or carOf(p) then return lineOf(c, carOf(p) and (c.lying and "The medics get you out of the car" or "Get out of the car") or "Stand still", nil, {warn = true}) end
      c.care = c.care + dt
      lineOf(c, "The medics look after " .. (c.who == "player" and "you" or "them"), nil, {progress = math.min(1, c.care / CARE_TIME)})
      if c.care < CARE_TIME then return end
      c.cared = true
      if c.who == "player" then
        vh.emit("ambulance", {})                 -- Injuries dresses the wounds
        healTo(p, 0.6 + more.line.gain(c))
        add(c, "first aid", price("aid"))
      else healTo(p, more.scene.helped(c) and 1.0 or 0.8) end
      for i = 1, #u.crew do crews.kneel(u, i) end
      log(string.format("%s looked after, health %d of %d", c.who, life(p)))
      return
    end
    -- then the way
    if more.scene.here(c) then                   -- several hurt: this one needs no ride
      healTo(p, 1.0)
      tell(c, "treated", 0)
      c.unit = nil
      if not more.scene.stay(c, u) then finish(c, "the medics looked after them. They can go home") return "home" end
      return finish(c, "one is looked after, the medics see to the next")
    end
    if c.lying then c.way = c.way or "ride" end
    if c.incident and c.who == "person" and not c.way and S.far(S.pos(ped), S.pos(p)) > 25 then c.way = "alone" end      -- nobody there to ask
    if c.who == "player" and not c.way then
      if c.state ~= "choice" then c.state = "choice" askWay(c, u) end
      return lineOf(c, "The medics wait for you")
    end
    if c.way == "stay" then c.unit = nil finish(c, "the medics leave you here. Take it easy") return "home" end
    if c.who == "player" and c.way == "now" then c.unit = u bring(c) return "home" end
    if not c.seat then
      local far = S.far(S.pos(p), S.pos(u.car)) > 50      -- no walk of two minutes with a wound, along a beach
      c.state, c.seat = "boarding", {who = c.who == "player" and "you" or "the patient", lift = c.lying or far or c.who == "person" and lying(p)}
      if c.seat.lift then
        c.dark, c.liftAt = true, now
        if c.lying then tell(c, "lifting") end
        vh.dim(1, 400, c.who == "player" and "The medics lift you into the ambulance" or "The medics lift them into the ambulance")
      end
    end
    if c.liftAt and now - c.liftAt < 700 then return end
    if c.liftAt then crews.fold(u) end
    if not c.loaded then
      lineOf(c, c.who == "player" and "Get in at the back" or "They get in at the back")
      local r = crews.board(u, p, now, c.seat)
      if not r then return end
      if c.dark then bright(c) end
      if r == "full" then                        -- no seat, or they do not get onto it
        log("nobody gets into the back of this ambulance")
        if c.who == "player" then bring(c) return "home" end
        healTo(p, 1.0)
        rescued(c)
        tell(c, "treated", 0)
        c.unit = nil
        finish(c, "nobody fits into the back, so the medics treat them here. They will be fine")
        return "home"
      end
      c.loaded = true
      return
    end
    if c.who == "person" and not c.way then
      if c.state ~= "choice" then c.state = "choice" askWay(c, u) end
      return lineOf(c, "The medics wait for you")
    end
    if c.who == "person" and c.way == "now" then bring(c) return "home" end
    if c.who == "person" and c.way == "ride" and not c.aboard then
      c.state, c.own = "boarding", c.own or {who = "you"}
      lineOf(c, "Get in at the back")
      local r = crews.board(u, ped, now, c.own)
      if not r then return end
      if r == "full" then bring(c) return "home" end
      c.aboard = true
    end
    return "ride"
  end
end
-- The ambulance goes without you: the case is over for you, it drives on until nobody sees it.
local function alone(c, u)
  tell(c, "driving")
  local name = rescued(c)
  local h = c.h
  local rest = {id = c.id, who = "person", ped = c.ped, h = h, keep = c.keep, items = {}}
  u.ended = function()
    letGo(rest, true)
    for _, s in ipairs({"arrived", "treated", "over"}) do tell(rest, s, s == "treated" and 0 or nil) end
    crewCount(false)
  end
  u.aboard = function(unit, now)
    local p = me()
    if not unit.sent then unit.sent = now crews.siren(unit, c.hurt >= 60 and "loud" or "quiet") crews.go(unit, kerb(h) or h) end
    local d = p and S.far(S.pos(p), S.pos(unit.car)) or 999
    if d > 230 or not n("ENTITY::IS_ENTITY_ON_SCREEN", unit.car) and d > 90 or now - unit.sent > 90000 then crews.over(unit, "out of sight, on its way to " .. h.name) end
  end
  c.unit, c.free, c.quiet = nil, true, true
  finish(c, name .. " is on the way to " .. h.name .. ". You can visit them there")
end
local TALK = {"You are doing well", "Keep still, it is not far", "The doctor knows that we are coming", "Nearly there"}
local function rideMenu(c)                       -- one key, then the question: the ride can be cut short in two ways
  if c.prompt or c.panel then return end
  c.prompt = vh.prompt{text = "Be there at once, or get out", on_use = onlyMine(c, function()
    if c.state ~= "riding" or c.panel then return end
    closePanels(c)
    c.panel = vh.call{name = "Medic", text = "What would you like?", yes = "Be there at once", no = "Get out here", seconds = 12, on_answer = onlyMine(c, function(id)
      c.panel = nil
      if c.state ~= "riding" then return end
      if id == "yes" then bring(c) elseif id == "no" then finish(c, "you got out early. Only the first aid is on the bill") else rideMenu(c) end
    end)}
  end)}
end
local function aboard(c)                         -- the ride, four times a second
  return function(u, now)
    if case ~= c or c.state == "dark" then return crews.halt(u) end
    if c.who == "person" and c.way == "alone" then return alone(c, u) end
    local ped, here = me(), S.pos(u.car)
    if not ped then return end
    if c.state == "there" then return crews.halt(u) end
    if c.state ~= "riding" then
      c.state, c.since, c.at, c.bestAt, c.stood, c.driven = "riding", now, here, now, now, 0
      if u.mark then vh.marker_remove(u.mark) u.mark = nil end
      crews.siren(u, c.hurt >= 60 and "loud" or "quiet")
      c.kerb = true
      c.to = kerb(c.h) and crews.road(kerb(c.h), 60) or nil
      c.rough, c.to = c.to == nil, c.to or c.h
      c.len = math.max(1, S.far(here, c.to))
      leaveCar(c)
      crews.go(u, c.to)
      rideMenu(c)
      tell(c, "driving")
      log(string.format("off to %s, %.0f m, the road there %s", c.h.name, c.len, c.rough and "not known yet" or "known"))
    end
    if carOf(ped) ~= u.car then                  -- it never drives on without you. Out of a moving one means you fell: the medics put you back in
      c.outAt = c.outAt or now
      crews.halt(u)
      if now - c.outAt > 1200 then
        if (c.quick or 0) > 2 and (c.fell or 0) < 3 and S.alive(ped) then
          local seat = crews.seat(u)
          if speed(u.car) > 0.6 and now - c.outAt < 9000 then return end
          if seat then
            if now - (c.liftAt or -9999) < 1500 then return end
            c.liftAt, c.lifts = now, (c.lifts or 0) + 1
            if c.lifts > 4 then c.quick = 0 return end
            n("TASK::CLEAR_PED_TASKS_IMMEDIATELY", ped, false, true)
            n("PED::SET_PED_INTO_VEHICLE", ped, u.car, seat)
            return
          end
        end
        if c.who == "person" then c.way = "alone" return alone(c, u) end
        return finish(c, "you got out early. Only the first aid is on the bill")
      end
      return
    end
    if c.outAt then                              -- back on the seat
      c.outAt, c.lifts, c.fell = nil, 0, (c.fell or 0) + 1
      log(string.format("fell out at %.0f m/s, put back in (%d)", c.quick or 0, c.fell))
      crews.go(u, c.to)
      c.at, c.stood = here, now
    end
    c.quick = speed(u.car)
    if c.rough and S.far(here, c.h) < 600 and now - (c.lookAt or 0) > 3000 then      -- close enough: the map knows its roads now
      c.lookAt = now
      local s = kerb(c.h)
      local r = s and crews.road(s, 60)
      if r then c.to, c.rough = r, false crews.go(u, r) end
    end
    local step, left = S.far(here, c.at), S.far(here, c.to)
    if step < 40 then c.driven = c.driven + step end
    c.at = here
    if speed(u.car) > 1 then c.moved, c.stood = c.moved or now, nil else c.stood = c.stood or now end
    if not c.best or left < c.best - 10 then c.best, c.bestAt = left, now end
    lineOf(c, c.who == "player" and TALK[math.min(#TALK, (now - c.since) // 25000 + 1)] or "To " .. c.h.name, distText(left), {progress = math.max(0, math.min(1, 1 - left / c.len))})
    if now - (c.saidAt or 0) > 5000 then         -- for the log: a ride that never ends has to say where it stood
      c.saidAt = now
      log(string.format("the ride: %.0f m to go, %.1f m/s, %.0f m driven, %s at %.0f %.0f", left, speed(u.car), c.driven, c.stood and string.format("stands for %.0f s", (now - c.stood) / 1000) or "moves", here.x, here.y))
    end
    if left < 16 or c.heldAt then
      c.heldAt = c.heldAt or now
      crews.halt(u)
      if speed(u.car) < 0.6 or now - c.heldAt > 5000 then
        log(string.format("there after %.0f s, %.0f m driven", (now - c.since) / 1000, c.driven))
        closePanels(c)
        crews.siren(u, "off")
        c.state, c.since, c.leaves = "there", now, 0
      end
      return
    end
    if not c.expected and left < 130 and hall.why(c.h) then c.expected = true doctor(c, function() end) end      -- standing there before you can see the place
    local stuck = not c.moved and now - c.since > START_MOST and "it does not drive off" or c.stood and now - c.stood > STAND_MOST and "it stands" or now - c.bestAt > NO_NEARER and "no nearer for four minutes" or
      now - c.since > RIDE_MOST and "it takes too long"
    if stuck then log("the ride is cut short: " .. stuck) return bring(c) end
    if c.stood and now - c.stood > 15000 and left < 60 then      -- the street in front of the house is full: the last steps are theirs (34 m to go, 2026-12-30)
      log(string.format("the last %.0f m on foot: the street is blocked", left))
      return bring(c)
    end
    if c.stood and now - c.stood > 7000 and now - (c.again or 0) > 7000 then c.again, c.pushes = now, (c.pushes or 0) + 1 crews.again(u, c.to, c.pushes)
    elseif not c.stood and c.pushes and c.moved and now - (c.again or 0) > 9000 then c.pushes = nil crews.go(u, c.to) end      -- it rolls again: calm as before
  end
end
local function lost(c)                           -- crew.lua's last word: the vehicle, its driver or the medics are gone
  return function(why)
    if case ~= c or not c.unit then return end
    if c.state == "coming" then return noWay(c, why) end
    c.unit = nil
    if c.state == "dark" then return end         -- you are on your way without it: the medics were back in it before the screen was dark (2026-12-25)
    finish(c, "the ambulance is lost: " .. tostring(why))
  end
end
local function orders(c)                         -- what a crew has to know of a case
  local o = {work = work(c), aboard = aboard(c), ended = lost(c), goal = function() local p = case == c and victim(c) return p and S.alive(p) and S.pos(p) or nil end,
    place = function() local p = case == c and victim(c) if p and S.alive(p) then return S.pos(p), p end end}
  o.bed = function() local p = case == c and victim(c) return p and (c.lying or lying(p)) and not carOf(p) or false end      -- who can walk needs no stretcher
  more.scene.orders(c, o)
  return o
end
local function send(c)
  local o = orders(c)
  o.name, o.cars, o.people = "Ambulance", CARS, MEDICS
  c.unit = crews.send(o)
  crewCount(true)
end
-- You lie on the ground, or are badly hurt, while the medics look after somebody else: you go first. A crew that is on its way or here comes to
-- you, the other one is dressed and goes. Not when they sit in the ambulance or in your car already.
local FIRST = {coming = true, care = true, choice = true}
local function youFirst()                        -- -> done, and the crew that is free for you, or nil
  local c = case
  if not c or c.who ~= "person" or not FIRST[c.state] or c.loaded then return false end
  local u = c.unit
  c.unit = nil                                   -- finish() does not send it away
  if u and not crews.turnTo(u) then crews.over(u, "somebody else goes first") u = nil end
  if S.alive(c.ped) then healTo(c.ped, 0.8) end
  tell(c, "treated", 0)
  finish(c, "you go first. The other one is dressed and will manage", {silent = c.state == "coming"})
  return true, u
end

-- ---------------------------------------------------------------------------------------------------- calling it
local function whyNot(o, crew)                   -- why nobody can come, or nil. crew: one that is free for you
  local p = me()
  if not p or not S.alive(p) or vh.paused() then return "Not now" end
  if case then return "Somebody is being looked after already" end
  if o.who ~= "none" and not crew and crews.busy() then return "The ambulance is still busy" end
  if mission() then return "Not in a mission" end
  if stars() > 0 and not (o.who == "player" and o.lying) then return "Not while the police are after you" end
  if #HOSPITALS == 0 then return "No hospital is known" end
  if hall.going() then return "Not now" end
  if hall.within and o.who ~= "none" then return "You are in the hospital" end
  if custodyAt and vh.ticks() - custodyAt < 5000 then return "Not in prison" end
  if vh.ticks() - arrestAt < 6000 and o.who ~= "person" then return "Not while you are under arrest" end      -- getting into the ambulance would count as running
  if o.who == "player" then
    if n("ENTITY::IS_ENTITY_IN_WATER", p) then return "Get out of the water first" end
    if hurtOf(p) < 2 and woundCount() == 0 and not o.id then return "You are not hurt" end
  end
end
local function call(o)                           -- {who, ped, id = the asker's, hurt}: -> the case, or nil and why
  local crew
  -- One is on its way to you already, called by yourself, and now you lie there: it is the same one. It was refused before, and the short way took you
  -- to a hospital while the medics still looked for you (2026-12-29).
  local on = case
  if on and o.who == "player" and o.id and on.who == "player" and on.state == "coming" and on.own then
    on.id, on.own, on.lying, on.hurt = o.id, nil, o.lying or on.lying, math.max(tonumber(on.hurt) or 0, tonumber(o.hurt) or 0)
    log("the ambulance that is on its way already comes for " .. tostring(o.id))
    tell(on, "coming")
    return on
  end
  if o.who == "player" and (o.lying or (tonumber(o.hurt) or me() and hurtOf(me()) or 0) >= 60) and (stars() == 0 or o.lying) and not mission() then crew = select(2, youFirst()) end
  if o.who == "person" then crew = more.scene.take(o) end
  local no = whyNot(o, crew)
  if no and crew then crews.over(crew, "nobody needs it") end
  if no then return nil, no end
  local p = o.who == "player" and me() or o.ped
  local h, d = nearest(S.pos(p))
  local c = {id = o.id or ID .. "-" .. vh.ticks(), keep = type(o.id) == "string" and o.id:find("^injuries") ~= nil, accident = byAccident(o), who = o.who, ped = p, lying = o.lying, incident = o.incident, hurt = tonumber(o.hurt) or hurtOf(p), h = h, from = S.pos(me()), state = "coming", start = vh.ticks(), items = {}}
  c.own = o.id == nil and o.who == "player" or nil      -- nobody else asked for it
  case = c
  tell(c, "coming")
  log(string.format("an ambulance for %s, hurt %d %%, to %s, %.0f m", c.who, c.hurt, h.name, d))
  if crew then
    for k, f in pairs(orders(c)) do crew[k] = f end
    c.unit = crew
    crewCount(true)
    log("the crew that is here already comes to " .. (c.who == "player" and "you" or "the next one"))
    if c.lying or c.who == "person" then return c end
    say("the medics come to you first")
  elseif cfg.real and crews.can() and not crews.reaches(S.pos(p)) then      -- known before anybody is told that one is on its way
    vh.after(1500, onlyMine(c, function() noWay(c, "no road near " .. (c.who == "player" and "you" or "them")) end))
  elseif cfg.real and crews.can() then
    local when = more.line.begin(c, function() send(c) end)
    if c.lying then return c end
    say((when and "an ambulance comes " .. when:gsub("%.$", "") or "an ambulance is on its way") .. (c.who == "player" and ". Stay where you are" or ". Stay with them"))
  else vh.after(1500, onlyMine(c, function() noWay(c, "real ambulances are off") end)) end
  return c
end
local function find(who)                         -- the person behind the text: each mod gets objects of its own
  for _, p in ipairs(vh.nearby_people(120, 48)) do if tostring(p) == who then return p end end
end
vh.on("hospital_ask", function(_, v)
  if type(v) ~= "table" or v.id == nil then return end
  local o = {id = v.id, from = v.from, who = v.who == "person" and "person" or "player", hurt = v.hurt, lying = v.lying == true and v.who ~= "person", incident = v.incident}
  if o.who == "person" then
    o.ped = find(tostring(v.ped))
    if not o.ped or not S.alive(o.ped) or v.ours ~= true and vh.has("story_person") and vh.story_person(o.ped) then      -- ours: somebody that mod made counts as one of the story's for the game
      return vh.emit("hospital_state", {id = v.id, state = "none", who = o.who})
    end
  end
  local c, why = call(o)
  if c then return end
  log("asked by " .. tostring(v.id) .. ", refused: " .. why)
  vh.emit("hospital_state", {id = v.id, state = "none", who = o.who})
end)
vh.on("hospital_stop", function(_, v)            -- whoever asked does not need it any more
  local c = case
  if type(v) == "table" and c and c.id == v.id and c.state ~= "dark" and c.state ~= "visit" then log("called off by the one who asked") finish(c) end
end)
local function callForMe() local c, why = call{who = "player"} if not c then say(why) end end
local function breakOff()
  local c = case
  if not c then return say("nothing is going on") end
  if c.state == "dark" then return say("a moment, you are nearly there") end
  if c.state == "visit" then closePanels(c) return visit(c, "leave") end
  finish(c, c.state == "coming" and "the ambulance turns back. Nothing to pay" or "broken off. Only what was done is on the bill")
end

-- ---------------------------------------------------------------------------------------------------- arriving
function doctor(c, fn)                           -- the one in the hall, the one outside, or another one: then fn(q or nil)
  if hall.within then return fn(hall.doctor()) end
  local s = c.kerb and kerb(c.h) or entrance(c.h)
  if not s then return fn(nil) end
  local function near() local q = outside and outside.h == c.h and outside.doctor return q and not q.over and S.alive(q.ped) and q end
  if near() and S.far(S.pos(near().ped), s) < 12 then return fn(near()) end
  if c.waiting and not c.waiting.over and S.alive(c.waiting.ped) then return fn(c.waiting) end      -- came out to the road for you
  vh.after(0, function()
    local q, why = S.person{model = DOCTORS[1], at = s, heading = s.h, pose = "clipboard", name = c.h.doctor, guest = true, stay = 240000}
    if not q then log("no doctor outside: " .. tostring(why)) end
    if case ~= c then S.leave(q, "nobody waits any more") return end
    if outside and outside.h == c.h and not near() then outside.doctor = q else c.waiting = q end
    fn(q)
  end)
end
local function handOver(c)                       -- in the hall: the doctor has them, and wants to know what you saw
  local name = rescued(c) or "The patient"
  local p, d = c.ped, hall.doctor()
  healTo(p, 1.0)
  S.pose(p, "ill")
  if d then n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", d.ped, p, 1500, 0.0, 0.0, 0.0) end
  tell(c, "treated", 0)
  local function over(id)
    if case ~= c then return end
    if id == "mine" then vh.emit("calm", {by = 0.15}) S.deed("made good", {points = 1, seen = "witness"}) end
    log("handed over in the hall: " .. tostring(id))
    c.free, c.ped = false, nil                   -- finish() leaves them here: they stay until you are gone
    handed[c] = true
    finish(c, name .. " is in good hands. You can visit them here for three days")
    c.ped = p
    local function gone()
      if not handed[c] then return end
      if hall.within or hall.going() then return vh.after(3000, gone) end
      handed[c] = nil
      letGo(c, true)
    end
    vh.after(3000, gone)
  end
  c.panel = vh.talk{name = c.h.doctor, ped = d and d.ped or nil, level = 4, seconds = 25, text = "We take it from here. That was close. What did you see?",
    options = c.accident and {{id = "mine", text = "It was my car. I did not see them in time."}, {id = "found", text = "I only saw them lie there."}} or
      {{id = "found", text = "They lay there, and nobody stopped."}, {id = "fast", text = "It went so fast. I just drove."}},
    on_answer = function(id) c.panel = nil over(id) end}
  if not c.panel then over() end
end
local function takeIn(c)                         -- the doctor walks somebody you brought towards the building
  if c.inside and S.alive(c.ped) then return handOver(c) end
  local name = rescued(c) or "The patient"
  doctor(c, function(q)
    if case ~= c then return end
    local p = c.ped
    if S.alive(p) then
      healTo(p, 1.0)
      n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", p, {x = c.h.x, y = c.h.y, z = c.h.z}, 1.0, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0)
      handed[c] = true
      vh.after(20000, function() if handed[c] then handed[c] = nil letGo(c) end end)      -- by then they are inside, or on their way as anybody
      if q then S.still(q.ped) n("TASK::TASK_GO_TO_ENTITY", q.ped, p, -1, 1.6, 1.2) end
    end
    tell(c, "treated", 0)
    c.free = false
    local keep = c.ped
    c.ped = nil                                  -- finish() leaves them to the 20 seconds above
    finish(c, name .. " is in good hands. You can visit them here for three days")
    c.ped = keep
  end)
end
local function intoHall(c, fn)                   -- from the entrance: dark for a moment, and whoever you brought comes along. No way in: fn() all the same
  c.tried, c.state, c.since, c.dark = true, "dark", vh.ticks(), true
  vh.after(0, function()
    local ped = me()
    if case ~= c or not ped then return end
    local on = keepDark(function(ms) vh.wait(ms) return case == c and me() == ped and S.alive(ped) end, c.h.name)
    vh.dim(1, 600, c.h.name)
    if not on(800) then return end
    c.frozen = ped
    if c.who == "person" and S.alive(c.ped) then c.waits = c.ped n("ENTITY::FREEZE_ENTITY_POSITION", c.ped, true) end      -- the ground goes when you do
    local within, why = hall.bring(c.h, ped, on, c.lying)
    if why == "stopped" or case ~= c then return end
    if within and c.waits then c.inside = hall.along(c.waits, on) end
    if within and c.who == "player" then more.guards.place(ped, on) end      -- after the ride as well
    if case ~= c then return end
    fn()
    if on(600) then bright(c) end
  end)
end
function arrive(c, how)                          -- at the entrance or in the hall, on your feet
  if not c.tried and not hall.within and not hall.why(c.h, c.lying) then return intoHall(c, function() arrive(c, how) end) end
  c.came = true
  log("at " .. c.h.name .. ", " .. how .. (hall.within and ", in the hall" or ", at the entrance"))
  tell(c, "arrived")
  c.state, c.since = "visit", vh.ticks()
  if c.mark then vh.marker_remove(c.mark) c.mark = nil end
  vh.emit("guide_off", {from = "Hospital"})
  if c.unit then local u = c.unit c.unit = nil crews.over(u, "it has brought somebody") crewCount(false) end
  if c.who == "person" then return takeIn(c) end
  if more.guards.on() then                      -- they take you along: no talk with the doctor, only the way is on the bill
    if me() then healTo(me(), 0.6) end
    return vh.after(2500, onlyMine(c, function() more.leave(c) end))
  end
  doctor(c, function(q)
    if q and me() then n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", q.ped, me(), 1500, 0.0, 0.0, 0.0) end
    vh.after(1200, onlyMine(c, function() visit(c) end))
  end)
end

-- ---------------------------------------------------------------------------------------------------- with the doctor
local FOUND = {{15, "Bruises, nothing worse"}, {45, "Cuts and a sprain"}, {75, "Deep cuts, and you lost blood"}, {101, "You lost a lot of blood. It was close"}}
local function finding(hurt) for _, f in ipairs(FOUND) do if hurt < f[1] then return f[2] end end end
-- The doctor asks how it happened. True answers are worth something: without an X-ray they know where to look. A lie about drink makes you sick.
local function talkItOver(c)
  local v = c.v
  local q = hall.within and hall.doctor() or outside and outside.h == c.h and outside.doctor or nil
  c.asking = true
  questions.ask{name = c.h.doctor, ped = q and not q.over and q.ped or nil, kind = woundKind, on_done = onlyMine(c, function(r)
    v.told, c.asking = r.asked > 0 and r or nil, nil        -- closed at once: it may be asked again
    if r.lied then vh.emit("calm", {by = -0.15}) end
    log(string.format("asked: %s, out for a moment %s, drink %s%s%s", tostring(r.how), tostring(r.faint), tostring(r.drink), r.wrong and ", the wound says something else" or "", r.lied and ", that was a lie" or ""))
    vh.after(300, onlyMine(c, function() visit(c) end))
  end)}
end
local function verdict(c, sure)                  -- what the doctor thinks, by the examination and what you said
  local r = c.v.told
  if not r then return sure and "The X-ray shows nothing else." or "I may have missed something without an X-ray." end
  if r.lied then return "And I can smell the drink. The painkillers will make you sick." end
  if r.clear then return (sure and "The X-ray shows nothing else" or "You told me where to look, that helps") .. (r.drink and ". No strong painkillers with the drink." or ".") end
  return sure and "The X-ray shows nothing else." or "You do not tell me everything, so I may have missed something."
end
local function room(c, caption, minutes, fn)     -- something that takes time: dark for a moment, and the clock moves on
  vh.after(0, function()
    local ped = me()
    if case ~= c or not ped then return end
    local function on(ms) vh.wait(ms) return case == c and me() == ped and S.alive(ped) end
    c.dark, c.frozen = true, ped
    vh.dim(1, 700, caption)
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
    if not on(900) then return end
    passTime(minutes)
    fn(ped)
    if not on(1600) then return end
    bright(c)
    if not on(900) then return end
    visit(c)
  end)
end
local function leave(c, text)                    -- the end of a visit: bill, papers, and the word to whoever asked
  local v = c.v or {}
  local against = cfg.way and more.way.left(c)
  if v.exam and not v.care then
    started = keep("started", {day = S.day(), exam = v.exam, hurt = c.hurt, hidden = v.hidden, found = v.found})
    text = "you leave" .. (against and " " .. against or "") .. ". The examination counts for two more days, at any hospital"
  elseif v.care then started = keep("started", nil) end
  local sum = sumOf(c)
  if sum > 0 then
    local rows = {}
    for i, it in ipairs(c.items) do rows[i] = {it[1], it[2]} end
    report = keep("report", {place = c.h.name, doctor = c.h.doctor, day = S.day(), how = v.told and not v.told.wrong and questions.word(v.told.how) or nil, text = v.care and (cfg.way and more.way.paper(c) or finding(c.hurt)) or "Not treated yet", sum = sum, rows = rows})
  end
  if v.care then
    c.paid = c.keep                              -- asked by Injuries: it heals its wounds and sends the bill
    tell(c, "treated", sum, v.care ~= "rest" and v.care or nil)
  end
  finish(c, text or against and "you leave " .. against .. ". Come back when it gets worse" or "all the best. It is " .. hhmm(clock()))
end
more.leave = leave
local function queue()                           -- how many are before you in the hall: whoever is there, and by day one at least
  local hour = S.hour()
  return math.max(hour >= 7 and hour < 22 and 1 or 0, math.min(4, hall.others()))
end
function more.cure(c, id, ped, good, minutes)    -- what a treatment does to you: "dress", "full", "night" or "op"
  local v = c.v
  local sure, clear = v.exam == "xray", v.told and v.told.clear
  vh.emit("ambulance", {})                       -- Injuries: every wound is dressed and splinted
  healTo(ped, id == "dress" and (sure and 0.75 or clear and 0.7 or 0.6) or id == "op" and 0.9 or (id == "night" or sure) and 1.0 or clear and 0.95 or 0.85)
  if id == "night" then
    vh.emit("slept", {hours = minutes / 60, good = good or 1, place = "hospital"})
    vh.emit("medicine", {cold = 999})
    vh.emit("calm", {by = 0.4})
  end
  log(string.format("treated: %s, health %d of %d", id, life(ped)))
end
function more.treat(c, id)                       -- one of the three treatments was chosen
  local minutes = id == "dress" and 20 or id == "full" and 90 or math.max(360, (480 - clock()) % 1440)      -- until eight in the morning, six hours at least
  add(c, id == "dress" and "dressings" or id == "full" and "treatment" or "treatment and a night in bed", price(id))
  if cfg.way and id == "night" then
    c.v.care = "full"
    more.way.night(c, minutes)
    return more.way.ward(c)
  end
  room(c, id == "night" and "A night in the hospital" or "The doctor treats you", minutes, function(ped)
    c.v.care = id
    more.cure(c, id, ped, 1, minutes)
  end)
end
function visit(c, how)                           -- the next question, by what was done already
  c.state, c.v = "visit", c.v or {}
  local v, h = c.v, c.h
  if how == "leave" then return leave(c) end
  if v.ward then return more.way.ward(c) end
  if v.turn == "wait" and not v.exam and more.way.meanwhile(c) then return end
  if not v.exam and halfDone() then
    v.exam, c.hurt = started.exam, math.max(c.hurt, tonumber(started.hurt) or 0)
    v.hidden, v.found = started.hidden, started.found
  end
  local pays = hasEconomy() and "A health insurance pays its part of the bill." or (cfg.account and "What neither your wallet nor your account holds is written off." or "What your wallet does not have is written off.")
  if not v.exam and not v.turn then              -- in the hall you are not the only one
    local k = hall.within and queue() or 0
    local desk = cfg.way and more.way.desk(c, k, woundCount())
    v.turn = k == 0 and "free" or (c.hurt >= 60 or woundCount() > 1) and "first" or nil
    if not v.turn then
      local minutes = desk and desk.minutes or 20 * k
      v.late = desk and desk.late
      return ask(c, {title = h.name, text = (desk and desk.text or h.doctor .. ":") .. " " .. (k == 1 and "One person is here before you." or k .. " people are here before you.") .. " You can wait your turn, or I see you at once.", note = pays, confirm = "Choose", cancel = "Leave",
        options = {{id = "wait", text = "Wait your turn, " .. minutes .. " minutes", right = "free"}, {id = "now", text = "Be seen at once", right = "$" .. price("turn")}}},
        function(id)
          if not id then return leave(c, "you leave without being examined") end
          v.turn = id
          log("others before you: " .. k .. ", chosen: " .. id)
          if id == "wait" then return room(c, "You wait your turn", minutes, function() end) end
          add(c, "seen at once", price("turn"))
          visit(c)
        end)
    end
  end
  if not v.exam then
    return ask(c, {title = h.name, text = h.doctor .. (v.turn == "first" and ": You go first. Let me see what it is." or ": Good that you are here. Let me see what it is."), note = pays, confirm = "Choose", cancel = "Leave",
      options = {{id = "look", text = "A quick look, 15 minutes", right = "$" .. price("look")}, {id = "xray", text = "With an X-ray, 45 minutes", right = "$" .. price("xray")}}},
      function(id)
        if not id then return leave(c, "you leave without being examined") end
        add(c, id == "look" and "examination" or "examination with an X-ray", price(id))
        room(c, "The doctor examines you", id == "look" and 15 or 45, function() v.exam = id end)
      end)
  end
  if not v.care then
    local sure = v.exam == "xray"
    local special = cfg.way and more.way.text(c)
    local worst = c.hurt >= 60 or woundCount() > 1 or v.told and v.told.faint or special and more.way.keeps(c)
    local clear = v.told and v.told.clear
    local options = {{id = "dress", text = "Dressings and painkillers, 20 minutes", right = "$" .. price("dress")}, {id = "full", text = "Full treatment, 90 minutes", right = "$" .. price("full")},
      {id = "night", text = "Full treatment and a night in bed", right = "$" .. price("night")}}
    if cfg.way then options = more.way.offer(c, options, function(k) return "$" .. price(k) end) end
    if not v.told then options[#options + 1] = {id = "tell", text = "Tell the doctor how it happened", right = "free"} end
    return ask(c, {title = h.name, text = h.doctor .. ": " .. finding(c.hurt) .. ". " .. (special or verdict(c, sure)) .. (worst and " I would keep you here." or ""),
      note = sure and "A full treatment brings you back to full health. " .. pays or "Without an X-ray a treatment brings you to " .. (clear and 95 or 85) .. " % at most. " .. pays, confirm = "Choose", cancel = "Leave",
      options = options},
      function(id)
        if not id then return leave(c) end
        if id == "tell" then return talkItOver(c) end
        if cfg.way and more.way.chose(c, id) then return end
        more.treat(c, id)
      end)
  end
  if not v.home then
    v.home = true
    local options = {{id = "go", text = "No, thank you"}, {id = "medicine", text = "Medicine to take home", right = "$" .. price("medicine")}, not c.keep and {id = "check", text = "A check-up in two days", right = "free"} or nil}
    if cfg.after then
      more.after.home(c, options)
      if #options == 1 then return leave(c, v.bye) end
    end
    return ask(c, {title = h.name, text = h.doctor .. ": That will heal. Do you need anything else?", confirm = "Choose", cancel = "Leave", options = options},
      function(id)
        if id == "medicine" then
          add(c, "medicine", price("medicine"))
          vh.emit("medicine", {cold = 48})
        elseif id == "check" then
          checkup = keep("checkup", {id = h.id, day = S.day() + 2, hour = 10})
          tellCheckup()
          v.bye = "the check-up is in two days from 08:00, free. Miss it and nothing is lost"
        end
        if cfg.after and more.after.took(c, id) then v.home = nil return visit(c) end
        leave(c, v.bye)
      end)
  end
  leave(c)
end

-- ---------------------------------------------------------------------------------------------------- at the entrance on your own
local function visitHere(h, ready)               -- a visit without an ambulance; ready: something was paid for already
  local no = whyNot{who = "none"}
  if no then return nil, say(no) end
  local c = {id = ID .. "-" .. vh.ticks(), who = "player", ped = me(), hurt = hurtOf(me()), h = h, state = "visit", start = vh.ticks(), items = {}, v = ready}
  case = c
  if outside and outside.prompt then vh.note_close(outside.prompt) outside.prompt = nil end
  tell(c, "arrived")
  return c
end
local WHY = {["a mission"] = "not in a mission", ["trouble a moment ago"] = "not while somebody may be after you. Wait a moment where it is quiet"}
local function goIn(h)                           -- asked for at the entrance
  local ped = me()
  if hall.within or hall.going() or case or not ped then return end
  local no = hall.why(h)
  if no then return say(WHY[no] or "nobody can see you inside now. The doctor is at the entrance") end
  if carOf(ped) then return say("get out of the car first") end
  vh.after(0, function()
    local function on(ms) vh.wait(ms) return me() == ped and S.alive(ped) and not mission() end
    vh.dim(1, 600, h.name)
    local ok, why
    if on(800) then ok, why = hall.bring(h, ped, keepDark(on, h.name)) end
    vh.dim(0, 800)
    if not ok and why and why ~= "stopped" then say("no way in was found here. The doctor sees you outside") end
  end)
end
-- The check-up: the doctor looks at it and hears how you are. Whatever you say, it is free.
function more.pedAt(h)                           -- the doctor you stand in front of, or nil
  return hall.within and hall.doctor() and hall.doctor().ped or outside and outside.h == h and outside.doctor and not outside.doctor.over and outside.doctor.ped or nil
end
function more.pass(h, caption, minutes, fn)      -- something that takes time, without a case: dark for a moment
  vh.after(0, function()
    local ped = me()
    if not ped or case or hall.going() then return end
    local function on(ms) vh.wait(ms) return me() == ped and S.alive(ped) and not mission() end
    vh.dim(1, 700, caption)
    if on(900) then
      passTime(minutes)
      fn(ped)
      on(1200)
    end
    vh.dim(0, 800)
  end)
end
local function lookAfter(h)
  checkup = keep("checkup", nil)
  S.undate("checkup")
  local ped = me()
  local function good(text, share)
    if me() == ped then healTo(ped, share or 1.0) end
    say(text)
  end
  if more.after.check(h, more.pedAt(h), good, h.doctor) then return end
  local shown = vh.talk{name = h.doctor, ped = more.pedAt(h), level = 4, seconds = 40,
    text = "There you are. It has closed well. How do you feel?", options = {{id = "well", text = "As good as new."}, {id = "sore", text = "It still hurts at night."}, {id = "head", text = "I sleep badly since then."}},
    on_answer = function(id)
      if id == "sore" then vh.emit("medicine", {cold = 24}) return good("something for the night, on the house. Full health, nothing to pay") end
      if id == "head" then
        vh.emit("calm", {by = 0.25})
        return good("you talk about it for a while. That helps more than pills. Full health, nothing to pay")
      end
      good("the check-up looks good. Full health, nothing to pay")
    end}
  if not shown then good("the check-up looks good. Full health, nothing to pay") end
end
local doorPanel
local function door(h)                           -- what do you need? At the entrance, or in the hall
  if case or doorPanel or hall.going() then return end
  local ped = me()
  if not ped or not S.free() then return say("not now") end
  local q, options = visitor(h, hall.within), {}
  local hurt = hurtOf(ped) > 1 or woundCount() > 0
  options[1] = {id = "doctor", text = halfDone() and "Go on with your treatment" or "See the doctor", why = not hurt and "You are not hurt" or nil}
  if checkup and checkup.id == h.id and S.minute() >= checkup.day * 1440 + 480 then options[#options + 1] = {id = "check", text = "Your check-up", right = "free"} end
  if q then options[#options + 1] = {id = "visit", text = "Visit " .. q.name} end
  options[#options + 1] = {id = "medicine", text = "Medicine to take home", right = "$" .. price("medicine")}
  more.after.door(h, options)
  doorPanel = W.decide{window = {look = "counter", icon = "heart", facts = function() return patient{who = "player", items = {}} end}, title = h.name, text = h.doctor .. ": What can we do for you?", options = options, confirm = "Choose", cancel = "Nothing", seconds = 60, on_answer = function(id)
    doorPanel = nil
    if id == "doctor" then
      local c = visitHere(h)
      if c then visit(c) end
    elseif id == "check" then lookAfter(h)
    elseif id == "visit" then seeVisitor(h, q, hall.within and hall.patient() and hall.patient().name == q.name and hall.patient().ped or nil)
    elseif more.after.chose(h, id) then return
    elseif id == "medicine" then
      vh.emit("medicine", {cold = 48})
      if cfg.after then more.after.plan(h.name) end
      vh.note{kind = "receipt", title = h.name, text = charge(h.name, "medicine", price("medicine")), amount = "$" .. price("medicine")}
    end
  end}
end

more.way = load(vh.read_file("way.lua"), "=way")()(vh, {n = n, S = S, log = log, cfg = cfg, whose = whose, ask = ask, add = add, price = price, room = room, visit = visit, life = life, cure = more.cure, treat = more.treat,
  case = function() return case end, busy = function() return hall.going() end, kind = function() return woundKind end,
  friend = function() for _, q in ipairs(helped) do if q.name and not q.accident and since(q.day, 30) and not since(q.day, 0) then return q.name end end end})
more.after = load(vh.read_file("after.lua"), "=after")()(vh, {n = n, S = S, log = log, cfg = cfg, whose = whose, me = me, drank = questions.drank, hurt = hurtOf, doctor = more.pedAt, pass = more.pass,
  case = function() return case end, busy = function() return hall.going() end, clear = function() more.way.clear() end,
  gain = function(p, share) local h, max = life(p) healTo(p, math.min(1, h / max + share)) end,
  take = function(p, share)                        -- the hospital takes it: that was no hit, and the others are told so
    local h, max = life(p)
    local to = math.max(math.floor(max * 0.5), math.floor(h - max * share))
    if to >= h then return end
    n("ENTITY::SET_ENTITY_HEALTH", p, to, nil, false, false)
    vh.emit("health_taken", {by = h - to})
  end,
  spot = function() local p = me() local h = p and nearest(S.pos(p)) return h and place(h) or nil end})
more.scene = load(vh.read_file("scene.lua"), "=scene")()(vh, {log = log, tell = tell})
more.line = load(vh.read_file("line.lua"), "=line")()(vh, {n = n, S = S, log = log, cfg = cfg, me = me})
hall = load(vh.read_file("hall.lua"), "=hall")()(vh, {n = n, log = log, S = S, cfg = cfg, door = door, see = seeVisitor,
  busy = function() return case ~= nil or more.guards ~= nil and more.guards.on() end, dark = function() return case ~= nil and case.dark == true end, find = function(id) return BY[id] end,
  look = function(h) return DOCTORS[#h.name % 2 + 1] end, visitor = function(h) return visitor(h, true) end,
  out = function(h)                              -- in front of the doctor's place outside, looking at the road
    local s = entrance(h)
    return s and before(s, 1.4) or nil
  end,
  left = function()                              -- you have walked out: a question of the doctor is over with it
    local c = case
    if c and c.state == "visit" and not c.dark then closePanels(c) questions.close() visit(c, "leave") end
  end})

more.guards = load(vh.read_file("guards.lua"), "=guards")()(vh, {n = n, S = S, log = log, hall = hall, runs = runs, case = function() return case ~= nil end, quiet = function() back = nil end})

-- People outside while you are near: by day a patient, and the doctor at the entrance where nobody can see you inside. Never before your eyes from close by.
local CHAT = {{"The food is terrible, but the nurses are kind.", "Get well soon."}, {"I only came out for some air.", "It does you good."}, {"Two more days, they say. They said that on Monday, too.", "Hang in there."}}
local function chat(q)
  local t = CHAT[(vh.ticks() // 1000) % #CHAT + 1]
  vh.talk{ped = q.ped, name = "Patient", text = t[1], options = {{id = "a", text = t[2]}, {id = "b", text = "Goodbye."}}, seconds = 20, on_answer = function() end}
end
local function clearOutside(how)
  local o = outside
  outside = nil
  if not o then return end
  if o.prompt then vh.note_close(o.prompt) end
  S.strike(o.things)
  o.gone = true
  for _, k in ipairs({"doctor", "patient"}) do if o[k] then S.leave(o[k], "you are gone", how) end end
end
local function openDoor(o)
  if not o.s then return end
  if hall.byDoor(o.h) then                         -- its own doors are open: you just walk in
    if o.prompt then vh.note_close(o.prompt) o.prompt, o.way = nil, nil end
    return
  end
  local way = hall.why(o.h) == nil and "in" or "talk"      -- in, where the doctor is; with trouble behind you, or no way in, they speak to you here
  if o.prompt and o.way == way then return end
  if o.prompt then vh.note_close(o.prompt) end
  o.way = way
  o.prompt = vh.prompt{text = way == "in" and "Go into the hospital" or "Talk to the doctor", at = {x = o.s.x, y = o.s.y, z = o.s.z + 1.0}, radius = NEAR_DOOR, on_use = function() if outside ~= o then return elseif hall.why(o.h) == nil then goIn(o.h) else door(o.h) end end}
end
local function populate(o)                       -- in a timer: the game takes a moment for each of them
  local h, s = o.h, o.s
  o.tries, o.at = o.tries + 1, vh.ticks()
  vh.after(0, function()
    if outside ~= o or o.doctor then return end
    local within = hall.ready(h)                 -- the doctor is inside
    local q, why
    if within then o.filled = true
    else
      q, why = S.person{model = DOCTORS[#h.name % 2 + 1], at = s, heading = s.h, pose = "clipboard", name = h.doctor}
      if outside ~= o then S.leave(q, "you are gone", "now") return end
      o.doctor = q
      log("a doctor outside " .. h.name .. ": " .. (q and "there" or tostring(why)))
    end
    if not within and cfg.things and not o.things then          -- a bed and a drip behind the doctor, towards the building
      local a = s.h
      local function at(side, back) return {x = s.x + math.cos(a) * side + math.sin(a) * back, y = s.y + math.sin(a) * side - math.cos(a) * back, z = s.z} end
      local set = S.things{{model = "prop_am_gurney_01a", at = at(-2.6, 0.8), heading = a}, {model = "prop_am_stand_iv_01a", at = at(-3.7, 0.8), heading = a}, {model = "prop_am_wheelchair_folded_01a", at = at(-1.7, 1.2), heading = a}}
      if o.gone then S.strike(set) return end
      o.things = set
      log("things outside: " .. (set and #set or 0) .. " of 3")
    end
    local hour = S.hour()
    if not q and not within or o.patient or hour < 8 or hour >= 21 then return end
    vh.wait(1200)
    if outside ~= o or S.room() < 1 then return end
    local a, known = s.h, visitor(h)
    local side = s.dx and 2.4 or 5               -- along the front of the house, where it may not be far to the next corner
    local at = {x = s.x + math.cos(a) * side, y = s.y + math.sin(a) * side, z = s.z}
    if S.seen(at) and me() and S.far(S.pos(me()), at) < 45 then return end
    q = S.person{model = known and known.key or PATIENTS[S.day() % 2 + 1], at = at, heading = a, pose = known and "arms" or hour % 2 == 0 and "ill" or "phone", name = known and known.name or "Patient",
      text = known and "Visit " .. known.name or "How are you?", on_use = function(p) if known then if not known.seen then seeVisitor(h, known) end else chat(p) end end}
    if outside ~= o then S.leave(q, "you are gone", "now") return end
    o.patient = q
  end)
end
local function lookOutside(p, now)               -- once a second
  local at = S.pos(p)
  local h, d = nearest(at)
  if doorPanel and (hall.within and hall.strayed(p) or not hall.within and (not h or d > 12)) then W.close(doorPanel) doorPanel = nil end
  if outside and (not h or outside.h ~= h or d > 110 or mission() or hall.within) then clearOutside() end
  if not h or d > 90 then return end
  if cfg.inside then askCrew(now) end
  if hall.within or hall.going() then return end
  local s = entrance(h, at.z)
  if not s then return end
  if not outside and (case or S.free()) then outside = {h = h, s = s, tries = 0, at = -99999} end
  local o = outside
  if not o then return end
  if o.doctor and o.doctor.over then o.doctor = nil end
  local empty = not o.doctor and not (o.filled and hall.ready(h))
  if cfg.people and empty and not case and not hall.staff and S.free() and o.tries < 3 and now - o.at > 8000 and S.room() > 0 and (d > 45 or not S.seen(s)) then populate(o) end
  if not case and S.free() and not carOf(p) and d < 30 then openDoor(o) elseif o.prompt then vh.note_close(o.prompt) o.prompt = nil end
end

-- ---------------------------------------------------------------------------------------------------- in your own car
local function yourCar(p)                        -- the last one you drove, close by and with a free seat -> car, seat; or nil and why
  local car = n("PLAYER::GET_PLAYERS_LAST_VEHICLE")
  if car == 0 or not S.there(car) then return nil, "You have no car here" end
  if S.far(S.pos(car), S.pos(p)) > 40 then return nil, "Your car is too far away" end
  if not n("VEHICLE::IS_VEHICLE_DRIVEABLE", car, false, false) then return nil, "Your car does not drive" end
  for seat = 0, math.min(3, (n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", car) or 0) - 1) do
    if n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, seat) then return car, seat end
  end
  return nil, "Your car has no free seat"
end
local function takeInCar(ped)
  local no = whyNot{who = "none"}
  if no then return say(no) end
  local car, seat = yourCar(ped)
  if not car then return say(seat) end
  local h = nearest(S.pos(ped))
  local c = {id = ID .. "-" .. vh.ticks(), who = "person", ped = ped, hurt = hurtOf(ped), h = h, state = "lift", start = vh.ticks(), items = {}}
  case = c
  vh.emit("aid_taken", {who = tostring(ped)})
  vh.after(0, function()
    c.dark = true
    vh.dim(1, 400, "You help them into your car")
    vh.wait(600)
    if case ~= c then return end
    if not S.alive(ped) or not S.there(car) then return finish(c, "it did not work") end
    healTo(ped, 0.5)
    n("TASK::CLEAR_PED_TASKS", ped, false, false)
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, true)
    n("PED::SET_PED_KEEP_TASK", ped, true)
    n("PED::SET_PED_INTO_VEHICLE", ped, car, seat)
    vh.wait(500)
    if case ~= c then return end
    bright(c)
    if carOf(ped) ~= car then return finish(c, "they do not stay in your car. Call an ambulance for them") end
    c.kerb = true                                -- the doctor comes out to the car
    c.car, c.state, c.since, c.len = car, "car", vh.ticks(), math.max(1, S.far(S.pos(car), h))
    tell(c, "driving")
    c.mark = vh.marker_add((function(s) return {x = s.x, y = s.y, z = s.z} end)(place(h, true)), "objective")
    if c.mark then vh.marker_colour(c.mark, "green") vh.marker_name(c.mark, h.name) end
    lead(h, true)
  end)
end
local function drives(c, now, ped)               -- four times a second, while somebody sits in your car
  local p, car = c.ped, c.car
  if not S.alive(p) then return beyond.note(c) end
  if not S.there(car) then return finish(c, "your car is gone, they go on by themselves") end
  if carOf(p) ~= car then
    c.outAt = c.outAt or now
    if now - c.outAt > 2000 then finish(c, "they got out") end
    return
  end
  c.outAt = nil
  local here = S.pos(car)
  if S.far(here, S.pos(ped)) > 150 then return finish(c, "you left them behind, they go on by themselves") end
  local h, d = nearest(here)
  if d < 120 then kerb(h, here.z) end
  if h ~= c.h and d < 60 then c.h = h end        -- another one than planned is just as good
  local left = S.far(here, place(c.h, true))
  local close = left < 30
  vh.task_line("hospital", {left = "Somebody hurt in your car", mid = close and "Stop here" or "Drive to " .. c.h.name, right = distText(left), progress = math.max(0, math.min(1, 1 - left / c.len)), warn = close})
  if close and speed(car) < 1 then
    c.stood = c.stood or now
    if now - c.stood > 1200 then
      n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0)
      c.state, c.since = "getsout", now
    end
  else c.stood = nil end
end

-- ---------------------------------------------------------------------------------------------------- somebody hurt near you
-- With Injuries on its own prompt comes first (a bandage); whoever was bandaged can then be taken along. So there are never two prompts.
local found, aided = {}, {}                      -- found: who lies there -> {ped, since, prompt}
vh.on("aid", function(_, v) if type(v) == "table" and v.from == "injuries" and type(v.who) == "string" then aided[v.who] = vh.ticks() end end)
local function isHurt(p)
  if not S.alive(p) or not n("PED::IS_PED_HUMAN", p) or carOf(p) or n("PED::IS_PED_IN_COMBAT", p, me()) then return false end
  if vh.has("story_person") and vh.story_person(p) then return false end
  if aided[tostring(p)] and vh.ticks() - aided[tostring(p)] < 90000 then return true end
  if runs("injuries") then return false end
  local h, max = life(p)
  return lying(p) and (n("PED::WAS_PED_KNOCKED_OUT", p) == true or n("TASK::IS_PED_IN_WRITHE", p) == true or h <= max * 0.6)
end
local helpPanel
local function helpMenu(ped)
  if case or helpPanel then return end
  local car, why = yourCar(me())
  helpPanel = vh.decide{title = "Somebody is hurt", text = "They need a hospital.", note = "It costs you nothing.", confirm = "Choose", cancel = "Not now", seconds = 40,
    options = {{id = "call", text = "Call an ambulance", why = whyNot{who = "person"}}, {id = "car", text = "Take them in your car", why = not car and why or nil}},
    on_answer = function(id)
      helpPanel = nil
      if not id or not S.alive(ped) then return end
      if id == "car" then return takeInCar(ped) end
      local c, no = call{who = "person", ped = ped}
      if not c then say(no) end
    end}
end
local function dropFound(key) if found[key].prompt then vh.note_close(found[key].prompt) end found[key] = nil end
local function lookAround(p, now)                -- once a second
  local near = {}
  if cfg.others and not case and not hall.within and S.free() and not carOf(p) then
    for _, q in ipairs(vh.nearby_people(7, 6)) do
      if isHurt(q) then
        local key = tostring(q)
        near[key] = true
        found[key] = found[key] or {ped = q, since = now}
        local f = found[key]
        if not f.prompt and now - f.since >= 1500 then f.prompt = vh.prompt{text = "Get them to a hospital", entity = q, radius = 2.5, on_use = function() helpMenu(q) end} end
      end
    end
  end
  for key in pairs(found) do if not near[key] then dropFound(key) end end
  for key, at in pairs(aided) do if now - at > 90000 then aided[key] = nil end end
end
-- Badly hurt, and none of the parts that ask by themselves (Injuries, City services, Hardcore) is on: one question, at most every five minutes.
local offeredAt = -1e9
local function offer(p, now)
  if not cfg.offer or case or runs("injuries") or runs("city-services") or runs("hardcore") or now - offeredAt < 300000 or hurtOf(p) < 75 or whyNot{who = "player"} or not S.mayCall(3) then return end
  offeredAt = now
  S.called()
  vh.call{name = "Hospital", urgent = true, text = "You are badly hurt. Shall an ambulance come?", yes = "Yes, please", no = "I manage", seconds = 20, on_answer = function(id) if id == "yes" then callForMe() end end}
end

-- ---------------------------------------------------------------------------------------------------- after dying
local died, billAt
local loadedAt = -99999                            -- a save was loaded: a death before it is not in that save, so nobody is brought anywhere for it
vh.on("save_loaded", function() loadedAt, died = vh.ticks(), nil end)
vh.on("custody", function(_, v) custodyAt = type(v) == "table" and v.on and vh.ticks() or nil end)
vh.on("hospital_bill", function(_, v) if type(v) == "table" and not v.ours then billAt = vh.ticks() end end)
local function session() return vh.has("session") and vh.session() or nil end
local function away() return n("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS") or n("CAM::IS_SCREEN_FADED_OUT") end
local function checkAfter(c)                     -- "you were brought in": a short check, then you are free
  local h = c.h
  ask(c, {title = h.name, text = h.doctor .. ": You were brought in unconscious. We looked after you.", confirm = "Choose", cancel = "Get up", seconds = 60,
    options = {{id = "up", text = "Get up"}, {id = "rest", text = "Rest for two more hours", right = "$" .. price("rest")}}},
    function(id)
      if id ~= "rest" then return leave(c) end
      add(c, "two hours of rest", price("rest"))
      room(c, "You rest", 120, function(ped) healTo(ped, 1.0) vh.emit("calm", {by = 0.2}) c.v = {exam = "look", care = "rest", home = true} end)
    end)
end
local function wakeUp(d, id)                      -- id: Injuries was told with it that we bring you, so it does not
  for _ = 1, 60 do                               -- the game's own way back first
    if not away() then break end
    vh.wait(500)
  end
  local ped, h = me(), nearest(d)
  local loaded = d.at ~= nil and loadedAt >= d.at  -- vh.session() only changes with a start of the game: "save_loaded" says it, before or after "player_spawned"
  if loaded then log("after dying: a save was loaded instead, nobody is brought anywhere") end
  if loaded or not ped or not h or not S.alive(ped) or mission() or case or custodyAt and vh.ticks() - custodyAt < 5000 then return vh.emit("hospital_state", {id = id, state = "over", who = "player"}) end
  local paid = runs("injuries") or billAt and vh.ticks() - billAt < 20000      -- with Injuries on its bill is the one, also when that is switched off
  local c = {id = id, who = "player", woke = true, ped = ped, from = {x = d.x, y = d.y, z = d.z}, hurt = 80, h = h, state = "visit", start = vh.ticks(), items = {}, v = {exam = "look", care = "rest", home = true}}
  case = c
  if not paid then
    add(c, "emergency room", price("room"))
    vh.emit("hospital_bill", {amount = price("room"), ours = true})      -- Hardcore leaves its own bill out then
  end
  log("after dying: to " .. h.name .. (paid and ", somebody else has sent a bill" or ""))
  travel(c, 60, function(ok)
    c.state = "visit"
    if not ok then return finish(c, "you wake up where they found you") end
    if more.guards.on() then return vh.after(2500, onlyMine(c, function() leave(c) end)) end      -- no talk with the doctor: they take you along
    doctor(c, function() vh.after(2500, onlyMine(c, function() checkAfter(c) end)) end)
  end)
end
local modeWas = -99999                            -- a mode with rules of its own (Outbreak): a death in it ends it, and nobody brings you anywhere or sends a bill
vh.on("mode_on", function(_, v) if type(v) == "table" then modeWas = vh.ticks() end end)
vh.on("player_died", function()
  local p = me()
  local at = p and vh.ticks() - modeWas >= 10000 and S.pos(p)
  hall.died()
  if case then case.items = {} finish(case, "you are down", {silent = true}) end
  back = nil
  freeCar("you died")
  died = at and {x = at.x, y = at.y, z = at.z, at = vh.ticks(), session = session(), mission = mission(), custody = custodyAt ~= nil and vh.ticks() - custodyAt < 5000} or nil
end)
-- Injuries treated you at a clinic after another way there: nobody has to look for you any more, and no line goes on saying that they come.
vh.on("clinic_done", function(_, v)
  local c = case
  if type(v) == "table" and v.ok == true and c and c.who == "player" and (c.state == "coming" or c.state == "care" or c.state == "choice") then
    finish(c, "you were taken to a hospital another way", {silent = true})
  end
end)
vh.on("player_spawned", function(_, v)
  local why = type(v) == "table" and v.why or nil      -- "load", "death" or "switch" (since 2026-12-26); without it wakeUp looks for a load itself
  local d = (why == nil or why == "death") and died or nil
  died, tries = nil, 0
  mine()
  anOlderSave()
  back, parked = nil, nil                        -- what stood there is not from this game any more
  if case then finish(case, "the game was loaded", {load = true, silent = true}) end
  crews.stop("the game was loaded")
  if outside and outside.prompt then vh.note_close(outside.prompt) end
  outside = nil                                  -- stage.lua has let its people go
  hall.spawned()
  more.guards.stop("the game was loaded", true)
  for key in pairs(found) do dropFound(key) end
  if d and cfg.wake and not d.mission and not d.custody and d.session == session() then
    local id = ID .. "-" .. vh.ticks()
    vh.emit("hospital_state", {id = id, state = "waking", who = "player"})      -- at once: Injuries waits a moment for it before it brings you to its clinic
    vh.after(0, function() wakeUp(d, id) end)
  end
end)

-- ---------------------------------------------------------------------------------------------------- your company, and the way back
-- In the ambulance, in the dark and in the hall nobody can come along: the mods whose people go with you hear it (event "apart"), or they took the
-- seats of the medics.
local apart, apartAt = false, 0
local function tellApart(now)
  local c = case
  local on = hall.going() or hall.within ~= nil and hall.within.moved == true or c ~= nil and (c.state == "dark" or c.unit ~= nil and (c.state == "boarding" or c.state == "riding" or c.state == "there")) or leaving ~= nil
  if on == apart and (not on or now - apartAt < 3000) then return end
  apart, apartAt = on, now
  vh.emit("apart", {from = ID, on = on, why = "hospital"})
end
vh.on("own_arrest_state", function(_, v) if type(v) == "table" then arrestAt = v.state ~= "over" and v.state ~= "refused" and vh.ticks() or -1e9 end end)
local backPanel
local function noBack(why)
  back = nil
  if backPanel then vh.note_close(backPanel) backPanel = nil end
  if parked and S.far(parked.at, S.pos(me() or parked.e)) > 150 then return end      -- it waits until you are there, or a quarter of an hour
  freeCar(why)
end
local function offerBack(p, now)                 -- once a second
  if parked and not case then
    if not S.there(parked.e) then freeCar("looked at")
    elseif S.far(S.pos(p), parked.at) < 150 then freeCar("you are back")
    elseif now - parked.since > 900000 then freeCar("a quarter of an hour") end
  end
  local b = back
  if not b or backPanel then return end
  local s = place(b.h)
  if hall.within or hall.going() then b.out = nil return end
  if now - arrestAt < 6000 or custodyAt and now - custodyAt < 6000 then      -- City services asks you once they let you go, and knows now where you want to
    vh.emit("way_back", {from = ID, name = parked and "Your car" or "Where you were", x = b.x, y = b.y, z = b.z})
    return noBack("the police have you")
  end
  if case or carOf(p) or now - b.at > 600000 or S.far(S.pos(p), s) > 120 then return noBack("you go your own way") end
  if not S.free() then return end
  b.out = b.out or now
  if now - b.out < 4000 then return end
  local far = distText(S.far(S.pos(p), b))
  local options = {}
  if runs("rides") then options[1] = {id = "cab", text = parked and "A cab back to your car" or "A cab back to where you were", right = far} end
  if runs("map-markers") then options[#options + 1] = {id = "way", text = "Show me the way back", right = far} end
  b.tries = b.tries + 1
  if #options == 0 or b.tries > 10 then return noBack("nothing to offer") end
  backPanel = vh.decide{title = b.h.name, text = parked and "You are out again. Your car stands where they picked you up." or "You are out again. How do you get on?", options = options, confirm = "Choose", cancel = "I walk on", seconds = 40,
    on_answer = function(id)
      backPanel = nil
      if back ~= b then return end
      back = nil
      local goal = {name = parked and "Your car" or "Where you were", x = b.x, y = b.y, z = b.z}
      if id == "cab" then vh.emit("ride_ask", goal)
      elseif id == "way" then goal.from = "Hospital" vh.emit("guide_to", goal) end
      log("the way back: " .. tostring(id))
    end}
end

-- ---------------------------------------------------------------------------------------------------- the clock
local nextLook, nextTell = 0, 0
vh.every(250, function()
  if vh.paused() then return end
  local now, p, c = vh.ticks(), me(), case
  if not p then return end
  if c then
    if now >= nextTell then
      nextTell = now + 3000
      vh.emit("event_running", {id = ID})        -- the street and the traffic keep still meanwhile
      if c.unit then crewCount(true) end
    end
    if not S.alive(p) then return end            -- "player_died" ends it
    local who = whose.look()                     -- the other one of the two is played: the treatment was not theirs, nor is the bill
    if who == "jason" or who == "lucia" then
      if c.mine and c.mine ~= who then return finish(c, "somebody else is played", {load = true, silent = true}) end
      c.mine = who
    end
    -- Nobody stays in the dark: a step that broke in the middle (an error in it, somebody who vanished) is over after 45 seconds of the game.
    -- The way "dark" has its own 90 seconds below.
    if c.dark and c.state ~= "dark" then
      c.darkTicks = (c.darkTicks or 0) + 1
      if c.darkTicks > 180 then
        c.darkTicks = nil
        log("dark for 45 s in state " .. tostring(c.state) .. ": given up")
        if c.state ~= "boarding" then return finish(c, "it broke off in the middle. Nothing more is charged") end
        bright(c)
      end
    else c.darkTicks = nil end
    if mission() then finish(c, "a mission begins. Nothing is lost")
    -- Who lies there bleeding is taken along, stars or not: they left again, and the short way took you there at once (2026-12-29)
    -- Somebody else lies there and the medics are with them or on their way: they go on without you, whatever you did meanwhile
    elseif stars() > 0 and c.who == "person" and c.unit and FIRST[c.state] then
      if not c.hunted then
        c.hunted, c.way = true, "alone"
        closePanels(c)
        log("the police are after you: the medics go on without you")
        say("the police are after you. The medics stay with whoever is hurt")
      end
    elseif stars() > 0 and not (c.lying and c.who == "player") and c.state ~= "dark" and c.state ~= "visit" then finish(c, "the police are after you. The medics leave")
    elseif c.state == "dark" and now - c.since > 90000 then finish(c, "the way there broke off")
    elseif c.state == "visit" and (c.panel or c.asking) and not c.dark and (hall.within and hall.strayed(p) or not hall.within and place(c.h, c.kerb) ~= c.h and S.far(S.pos(p), place(c.h, c.kerb)) > 60) then      -- you walk away from the question
      closePanels(c)
      questions.close()
      visit(c, "leave")
    elseif c.state == "coming" then
      local u = c.unit
      local tells, share = more.line.step(c, now, 0.25)
      tells = more.scene.step(c, u) or tells
      if c.who == "person" and not S.alive(c.ped) then beyond.note(c)
      elseif c.who == "person" and S.far(S.pos(p), S.pos(c.ped)) > (c.incident and 300 or 150) then finish(c, "you left. The ambulance turns back")
      elseif tells then lineOf(c, tells, u and u.state == "driving" and u.far and distText(u.far) or nil, {progress = share})
      elseif u then lineOf(c, u.state == "driving" and "It is on its way" or u.state == "making" and "It has been called" or "The medics come to " .. (c.who == "player" and "you" or "them"), u.state == "driving" and u.far and distText(u.far) or nil) end
    elseif c.state == "there" then               -- everybody out
      local out = carOf(p) == nil
      if now - c.since > 9000 and not out then n("PED::_WARP_PED_OUT_OF_VEHICLE", p)
      elseif now - (c.leaves or 0) > 3000 then
        c.leaves = now
        if not out then n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0) end
        if c.who == "person" and S.alive(c.ped) and carOf(c.ped) then n("TASK::TASK_LEAVE_ANY_VEHICLE", c.ped, 0, 0) end
      end
      lineOf(c, "You are there")
      if out and c.unit and boxed(p, c.unit.car) then            -- up from the seat, but still in the box
        if now - c.since > 5000 then handOut(p, c.unit.car) else out = false end
      end
      if out and now - c.since > 1500 and (c.who == "player" or not carOf(c.ped) or now - c.since > 9000) then
        if c.who == "person" and carOf(c.ped) then n("PED::_WARP_PED_OUT_OF_VEHICLE", c.ped) end
        vh.task_line("hospital")
        if c.who == "player" then add(c, "ambulance", price("ride")) end
        arrive(c, "by ambulance")
      end
    elseif c.state == "boarding" and c.unit and c.unit.state == "back" then lineOf(c, "The medics get in")
    elseif c.state == "car" then drives(c, now, p)
    elseif c.state == "getsout" then
      vh.task_line("hospital", {left = "Somebody hurt in your car", mid = "The doctor comes"})
      if not carOf(c.ped) or now - c.since > 8000 then
        if carOf(c.ped) then n("PED::_WARP_PED_OUT_OF_VEHICLE", c.ped) end
        vh.task_line("hospital")
        arrive(c, "in your car")
      end
    end
  end
  hall.watch(p, now)
  more.guards.tick(now)
  tellApart(now)
  if now < nextLook then return end
  nextLook = now + 1000
  showAll(cfg.marks and not runs("injuries"))
  if not S.alive(p) then return end
  hall.look(p, now)
  beyond.write()
  more.way.tick(p)
  more.after.tick(p)
  lookOutside(p, now)
  lookAround(p, now)
  offer(p, now)
  offerBack(p, now)
end)
local function ended(why)                         -- by its name, so that the test can run it
  if why == "load" or why == "undo" or why == "fresh" then      -- another save: no bill for this one, and nobody moves you there
    leaving = nil
    if case then finish(case, "the game was loaded", {load = true, silent = true}) end
    hall.spawned()                                 -- nor put out of the hall
  end
  if case then finish(case, "switched off", {now = true, silent = true}) end
  -- On 2026-12-24 the part went off while you were getting out: nobody finished it, and you sat in the standing ambulance for good.
  if leaving then outAtOnce(leaving) leaving = nil end
  crews.stop("switched off")
  more.guards.stop("switched off", why == "load")
  back = nil
  more.after.stop()
  freeCar("switched off")
  if apart then vh.emit("apart", {from = ID, on = false}) end
  for c in pairs(handed) do letGo(c, true) end
  hall.stop()
  clearOutside()
  vh.task_line("hospital")
end
vh.on_stop(function(why) ended(why) end)

-- ---------------------------------------------------------------------------------------------------- what the others show
vh.on("places_ask", function()
  if runs("injuries") then return end            -- the same twelve, as its clinics
  local list = {}
  for i, h in ipairs(HOSPITALS) do list[i] = {name = h.name, x = h.x, y = h.y, z = h.z} end
  vh.emit("places", {from = "Hospitals", list = list})
end)
local function near() local p = me() if p then return nearest(S.pos(p)) end end
local function asked() return "The medics look after you and take you to a hospital. First aid and the ride: $" .. price("aid") + price("ride") .. "." end
vh.on("contacts_ask", function()
  local h, d = near()
  if not h then return end
  vh.emit("contacts", {from = ID, list = {{id = "ambulance", name = "Hospital ambulance", sub = "Takes you to a hospital", acts = {
      {act = "call", text = "I need an ambulance", right = "$" .. price("aid") + price("ride"), why = whyNot{who = "player"}, confirm = asked()},
      case and {act = "off", text = "Never mind"} or nil}},
    {id = "hospital", name = h.name, sub = "The nearest hospital, " .. distText(d), acts = {{act = "way", text = "Lead me there"}}}}})
end)
vh.on("contact_call", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  if v.act == "call" then callForMe() elseif v.act == "off" then breakOff() elseif v.act == "way" then local h = near() if h then lead(h) end end
end)
vh.on("web_ask", function()
  local p = me()
  if not p then return end
  local at, list = S.pos(p), {}
  for i, h in ipairs(HOSPITALS) do list[i] = {h = h, d = S.far(at, h)} end
  table.sort(list, function(a, b) return a.d < b.d end)
  local items = {{kind = "text", text = "Open day and night. Insured patients pay a fifth of it."}, {kind = "head", text = "What it costs"}}
  for _, r in ipairs({{"First aid by the medics", "aid"}, {"The ambulance", "ride"}, {"Examination", "look"}, {"Examination with an X-ray", "xray"}, {"Dressings", "dress"}, {"Full treatment", "full"}, {"With a night in bed", "night"}}) do
    items[#items + 1] = {text = r[1], right = "$" .. price(r[2]), tone = "quiet"}
  end
  items[#items + 1] = {kind = "head", text = "Near you"}
  for i = 1, math.min(5, #list) do items[#items + 1] = {text = list[i].h.name, sub = "Lead me there", right = distText(list[i].d), act = "way:" .. list[i].h.id} end
  vh.emit("web_site", {from = ID, id = "hospitals", name = "Hospitals of Leonida", about = "Prices and the way there", items = items})
end)
vh.on("web_do", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  local h = BY[tostring(v.act):match("^way:(.+)$") or ""]
  if h then lead(h) end
end)
vh.on("docs_ask", function()
  local list = {}
  if cfg.after then more.after.papers(list) end
  if type(report) ~= "table" then return #list > 0 and vh.emit("docs", {from = ID, list = list}) or nil end
  local items = {{kind = "card", text = "Discharge letter", sub = tostring(report.place), right = "$" .. math.floor(tonumber(report.sum) or 0), fields = {{"Doctor", tostring(report.doctor)}, {"Findings", tostring(report.text)}, report.how and {"Cause", tostring(report.how)} or nil}}}
  for _, r in ipairs(type(report.rows) == "table" and report.rows or {}) do items[#items + 1] = {text = tostring(r[1]), right = "$" .. math.floor(tonumber(r[2]) or 0), tone = "quiet"} end
  items[#items + 1] = {kind = "text", text = "Full prices, before a health insurance pays its part."}
  table.insert(list, 1, {id = "letter", group = "Health", name = "Discharge letter", sub = tostring(report.place), items = items})
  vh.emit("docs", {from = ID, list = list})
end)

-- ---------------------------------------------------------------------------------------------------- the page
local STATES = {coming = "the ambulance is on its way", care = "the medics are at work", choice = "the medics wait for your answer", boarding = "getting in", riding = "on the way to the hospital", there = "getting out", dark = "on the way to the hospital",
  visit = "with the doctor", lift = "getting into your car", car = "in your car, on the way to the hospital", getsout = "getting out"}
local page = vh.page("Hospital")
page:section("Now")
page:status("Right now", function() return case and STATES[case.state] or hall.within and "you are inside" or last end)
page:status("Nearest hospital", function() local h, d = near() return h and h.name .. ", " .. distText(d) or "-" end)
page:status("People you got there", function() return count end)
page:status("Bills that wait (in testing)", function() return bills.word() end)      -- in testing: a payment the game refused is kept and tried again
page:status("Check-up", function() local h = checkup and BY[checkup.id] return h and h.name .. (S.minute() >= checkup.day * 1440 + 480 and ": they expect you, free" or ": in " .. checkup.day - S.day() .. " days, free") or "none" end)
page:section("What to do")
page:action("Call an ambulance", callForMe)
page:help("In testing. A driver and two medics come to you, look after you and take you to the nearest hospital. Ride with them, or be there at once. $90 for first aid and $130 for the ride at normal prices. Needs SETTINGS > Labs > experimental spawning; without it you are brought there in the dark.")
page:action("Lead me to the nearest hospital", function() local h = near() if h then lead(h) else say("no hospital is known") end end)
page:help("Twelve hospitals, open day and night. Outside the entrance stands a doctor: talk to them.")
page:action("Help somebody hurt near me", function()
  local p, best = me(), nil
  if not p then return end
  for _, q in ipairs(vh.nearby_people(15, 12)) do
    if S.alive(q) and n("PED::IS_PED_HUMAN", q) and not carOf(q) and not (vh.has("story_person") and vh.story_person(q)) and (lying(q) or hurtOf(q) >= 25 or aided[tostring(q)]) then best = q break end
  end
  if best then helpMenu(best) else say("nobody near you is hurt") end
end)
page:help("Within 15 m. An ambulance takes them along, or you drive them in your own car. It costs you nothing. For three days you can visit them.")
page:action("Break it off", breakOff)
page:help("At any time. Only what was done until then is on the bill, and an examination counts for two more days.")
if page.settings then
  local set = page:settings({
    {id = "real", label = "A real ambulance drives up", section = "Settings", default = true, help = "In testing. Off: you are asked whether you want to be brought there in the dark."},
    {id = "line", label = "Somebody stays on the line", default = true, help = "In testing. How long the ambulance takes depends on the hour, a storm and other calls, and is said. Until it comes a voice tells you what to do now. Doing it helps. Off: it starts at once."},
    {id = "way", label = "The long way through the hospital", default = true, help = "In testing. The desk sorts who comes first, the examination may find more than you see, an operation needs your yes, a night has its small events, and leaving too early has a price. Off: three questions, as before."},
    {id = "after", label = "What comes after the hospital", default = true, help = "In testing. A sick note for work, tablets with a plan, a check-up that asks for them, a cast for a cracked bone, and donating blood every five days."},
    {id = "others", label = "Help for others", default = true, help = "Somebody lies hurt in front of you: a prompt. With Injuries on, bandage them first."},
    {id = "offer", label = "Offer an ambulance when it is bad", default = true, help = "Under a quarter of your health. Only when Injuries, City services and Hardcore are off: they ask by themselves."},
    {id = "people", label = "People outside the hospitals", default = true, help = "In testing. By day a patient, and a doctor where nobody can see you inside. Needs experimental spawning. Off: the place to go in or talk stays."},
    {id = "things", label = "A bed and a drip beside the doctor", default = false, help = "In testing. Three objects outside the entrance while you are near. Nobody has seen yet whether they stand well at all twelve."},
    {id = "marks", label = "Hospitals on the map", default = true, help = "Twelve red markers. With Injuries on, its clinics are the same places, so these stay away."},
    {id = "inside", label = "Go inside", default = true, help = "In testing. The doctor sees you in the hall: by ambulance, by the short way, or with one key at the entrance. Vice City Hospital and St. Vitus you simply walk into. Ten hospitals have no rooms in the game, they use the hall of St. Vitus; you come out where you went in. When it does not work, the doctor sees you outside."},
    {id = "wake", label = "Wake up in hospital after dying", default = true, help = "In testing. The game brings you back as always. Then you are taken to the nearest hospital: $300, and a short check. Not in missions, not in prison. With Injuries on, its bill is the only one, and you are brought here instead of to its clinic."},
    {id = "account", label = "Bills may be paid from the account", default = false, help = "In testing. On: a bill your wallet does not hold is booked from your account. Off: you pay what the wallet has and the rest is written off, as it was. With Economy on the bill goes there either way."},
  }, function(id, value)
    if id == "marks" then tries = 0 if not value then showAll(false) end end
    if (id == "people" or id == "things") and not value then clearOutside() end
    if id == "inside" and not value then if hall.within then hall.out() elseif not hall.going() then hall.clear() end end
  end)
  setmetatable(cfg, {__index = set})
end
page:section("Try it")
page:action("Test: somebody hurt in front of you", function()
  local p = me()
  if not p or not S.free() or case then return say("not now") end
  local at, a = S.pos(p), n("ENTITY::GET_ENTITY_HEADING", p) or 0
  vh.after(0, function()
    local q, why = S.person{model = PATIENTS[1], at = {x = at.x - math.sin(a) * 4, y = at.y + math.cos(a) * 4, z = at.z}, heading = a, pose = "ill", guest = true, stay = 600000, name = "Patient",
      text = "Get them to a hospital", on_use = function(o) helpMenu(o.ped) end}
    if not q then return say("nobody can be placed: " .. (({full = "three people of the mods are here already", model = "the game has no such person", spawn = "is experimental spawning on?"})[why] or tostring(why))) end
    local h, max = life(q.ped)
    n("ENTITY::SET_ENTITY_HEALTH", q.ped, math.floor(max * 0.5), nil, false, false)
  end)
end)
page:help("Somebody who feels ill stands in front of you. Stand in a street. It costs nothing.")
