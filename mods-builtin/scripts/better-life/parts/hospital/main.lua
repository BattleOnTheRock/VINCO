-- Hospital: an ambulance with a driver and two medics comes to you or to somebody hurt, looks after them and takes them to the nearest
-- hospital. There a doctor treats you in steps you choose. You may also drive somebody there yourself.
--   ambulance     crew.lua. When none can come (no road, experimental spawning off) you are asked whether you want to be brought there in the dark
--   hospitals     hospitals.txt: thirteen, on the map (Injuries marks the same ones: then its markers are enough). A doctor and a patient stand
--                 outside while you are near. The place is worked out at the road in front of the building and kept in the store
--   treatment     examination, treatment, what you take home: three questions, each can be left. What was done is on the bill, nothing else
--   going inside  rooms.lua: only two of the thirteen have rooms in the game's data; its own switch, off, in testing
--   after dying   its own switch, off: only after the game has brought you back by itself
-- Who pays: "hospital_ask" of Injuries: the treatment ends with "hospital_state" treated and its cost, Injuries heals the wounds and sends the
-- bill. Everybody else, and this page: the hospital sends its bill itself, and "treated" says so with billed = true. Never both.
-- Lying on the ground (part Bleeding out, "hospital_ask" with lying = true): nobody is asked anything, the medics lift you in. Two more states
-- then: "lifting" and "dark". "hospital_stop" {id}: the ambulance turns back.
-- Events: hears "hospital_ask" {id, who = "player"/"person", ped, hurt, at, lying}, "economy", "wounds", "aid", "custody", "hospital_bill"; sends
-- "hospital_state" {id, state, place, cost, who, billed, care}, "bill", "ambulance" (Injuries dresses the wounds), "medicine", "slept", "calm",
-- "deed", "news", "guide_to", "aid_taken", "hospital_bill", "places", "docs", "contacts", "web_site".
-- HEADINGS: the game's are radians, vh.road_near gives degrees.
local ID = "hospital"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local function n(name, ...) return vh.native(name, ...) end
local function log(text) vh.log("hospital: " .. text) end
local function say(text) vh.notify("Hospital: " .. text) end
local crews = load(vh.read_file("crew.lua"), "=crew")()(vh, {n = n, log = log, S = S})
local rooms = load(vh.read_file("rooms.lua"), "=rooms")()(vh, {n = n, log = log, S = S})
local cfg = setmetatable({}, {__index = {real = true, others = true, offer = true, people = true, marks = true, inside = false, wake = false}})

local CARS = {{"ambulance", 0x7F996E99}, {"ambulance2", 0xFA358EC9}}      -- with their looks, as City services has them
local MEDICS = {"s_m_x_aa_emt_00", "s_f_x_aa_emt_00", "s_m_x_aa_medicalstaff_00"}
local DOCTORS = {{"s_m_x_aa_medicalstaff_00", "s_f_x_aa_medicalstaff_00", "s_m_x_aa_emt_00"}, {"s_f_x_aa_medicalstaff_00", "s_m_x_aa_medicalstaff_00", "s_f_x_aa_emt_00"}}
local PATIENTS = {{"a_m_x_aa_hospitalpatients_mixed_mixed_mid_00", "a_m_y_aa_genpop_casual_mixed_mid_00"}, {"a_f_x_aa_hospitalpatients_mixed_mixed_mid_00", "a_m_y_aa_genpop_casual_mixed_mid_00"}}
local NAMES = {"Alex", "Sam", "Jordan", "Robin", "Casey", "Morgan", "Riley", "Jamie", "Taylor", "Drew"}
local SURNAMES = {"Alvarez", "Bennett", "Castillo", "Dubois", "Ortega", "Reyes", "Whitfield"}
local PRICES = {aid = 90, ride = 130, look = 60, xray = 190, dress = 120, full = 380, night = 900, medicine = 35, room = 300, rest = 60}      -- before Economy's level of prices
local CARE_TIME, NEAR_DOOR = 8, 3.0              -- seconds the medics need; metres from the doctor for the prompt
local START_MOST, STAND_MOST, NO_NEARER, RIDE_MOST = 20000, 90000, 240000, 900000      -- the ride: ms until something is wrong

-- ---------------------------------------------------------------------------------------------------- small things
local function me() return S.me() end
local function carOf(p) return S.car(p) end
local function speed(e) return n("ENTITY::GET_ENTITY_SPEED", e) or 0 end
local function mission() return vh.has("mission") and vh.mission() == true end
local function runs(part) return vh.better ~= nil and vh.better.running(part) == true end
local function stars() local p = me() return p and (n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0) or 0 end
local function price(k) return S.cost(PRICES[k]) end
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
local wounds, woundsAt = 0, -99999               -- as Injuries counts them
vh.on("wounds", function(_, v) wounds, woundsAt = type(v) == "table" and tonumber(v.count) or 0, vh.ticks() end)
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
local spots = vh.store.get("spots", {})          -- id -> {x, y, z, h}: where the doctor stands, once the game knew the road there
if type(spots) ~= "table" then spots = {} end
-- Beside the road, on the side of the building: 7 m from its middle and 8 m along it, clear of the marker of Injuries at the same place.
local function entrance(h, z)
  if spots[h.id] then return spots[h.id] end
  local r, way = crews.road({x = h.x, y = h.y, z = z or h.z}, 150)
  if not r then return end
  local d = S.far(r, h)
  if d < 1 then return end
  local off = math.min(7, d / 2)
  local s = {x = r.x + (h.x - r.x) / d * off + math.sin(way) * 8, y = r.y + (h.y - r.y) / d * off - math.cos(way) * 8, z = r.z}
  s.h = math.atan(h.x - r.x, r.y - h.y)          -- looking at the road
  spots[h.id] = s
  vh.store.set("spots", spots)
  log(string.format("%s: the entrance is taken to be at %.1f, %.1f, %.1f, %.0f m from the building", h.name, s.x, s.y, s.z, S.far(s, h)))
  return s
end
local function nearest(p)                        -- -> hospital, metres
  local best, bestD
  for _, h in ipairs(HOSPITALS) do
    local d = S.far(p, spots[h.id] or h)
    if not bestD or d < bestD then best, bestD = h, d end
  end
  return best, bestD
end
local function lead(h)                           -- Map markers draws the arrow; the ground there is not known before you are close
  local s = spots[h.id] or h
  vh.emit("guide_to", {name = h.name, x = s.x, y = s.y, z = s.z, from = "Hospital", kind = "hospital"})
  say("follow the arrow to " .. h.name .. (runs("map-markers") and "" or ". The arrow needs the part Map markers; the red markers on the map show the way as well"))
end
local marks, tries = {}, 0
local function place(want)                       -- one marker a call: right after a load the game refuses some
  for _, h in ipairs(HOSPITALS) do
    if marks[h.id] and not want then
      vh.marker_remove(marks[h.id])
      marks[h.id] = nil
    elseif want and not marks[h.id] then
      if tries >= 60 then return end
      tries = tries + 1
      local m = vh.marker_add({x = h.x, y = h.y, z = h.z}, "objective")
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
local started = vh.store.get("started", nil)     -- a treatment you left in the middle: {day, exam, hurt}
local report = vh.store.get("report", nil)       -- the last one: {place, day, text, sum, rows}
local checkup = vh.store.get("checkup", nil)     -- {id, day, hour}
local count = vh.store.get("count", 0)
local function put(key, v) vh.store.set(key, v) return v end
local function tellCheckup()
  local h = checkup and BY[checkup.id]
  if h then S.date("checkup", "Check-up: " .. h.name, checkup.day, checkup.hour or 10, spots[h.id] or h) end
end
vh.on("date_ask", tellCheckup)

-- Money: a bill to Economy, where a health insurance pays its part; without it what is in the wallet, and the rest is written off.
local function charge(from, what, sum)           -- -> what to say about it
  sum = math.floor(math.min(sum, 20000))
  if sum < 1 then return "Nothing to pay." end
  log(from .. ": " .. what .. ", $" .. sum)
  if hasEconomy() then
    vh.emit("bill", {from = from, what = what, amount = sum, kind = "medical"})
    return "The bill goes to Economy."
  end
  local part = math.floor(math.min(sum, vh.cash() or 0))
  if part < 1 or not vh.cash_take(part) then return "Your wallet is empty: the bill is written off." end
  return part < sum and "Paid with $" .. part .. ", the rest is written off." or "Paid from your wallet."
end

-- ---------------------------------------------------------------------------------------------------- one case at a time
-- case: {id, who = "player"/"person", ped, hurt, h = hospital, keep = Injuries heals and pays, state, unit, items = {{what, sum}}, v = visit}
--   coming > care > choice > boarding > riding > there > visit        dark: on the way without a ride; car: in your own car
local case, last, outside, within = nil, "nothing yet", nil, nil
local visit, arrive, travel, finish, doctor      -- further down
local handed = {}                                -- people on their way in with the doctor
local custodyAt                                  -- when Prison last said that you serve a sentence
local function tell(c, state, cost, care)          -- care: "dress", "full" or "night"; Injuries heals everything only for the last two
  c.said = state
  vh.emit("hospital_state", {id = c.id, state = state, who = c.who, place = c.h and c.h.name, cost = cost, billed = cost and not c.keep or nil, care = care})
end
local function victim(c) if c.who == "player" then return me() end return c.ped end
local function closePanels(c)
  for _, k in ipairs({"panel", "prompt"}) do if c[k] then vh.note_close(c[k]) c[k] = nil end end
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
  if c.frozen then if S.there(c.frozen) then n("ENTITY::FREEZE_ENTITY_POSITION", c.frozen, false) end c.frozen = nil end
  if c.dark then vh.dim(0, 600) c.dark = nil end
end
-- You leave the ambulance: it stops first, and drives on only when you are out (on 2026-12-24 somebody fell out of the moving one).
local leaving                                    -- the ambulance you are getting out of: the part may stop in the middle of it
local function outAtOnce(u)                      -- the part stops: nobody would finish what setDown began
  local p = me()
  if p and u and u.car and S.there(u.car) and carOf(p) == u.car then u.kept = true n("PED::_WARP_PED_OUT_OF_VEHICLE", p) end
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
    if leaving == u then leaving = nil end
    if u.state ~= "gone" then vh.wait(800) crews.over(u, text) end
  end)
end
-- The end of a case. o.load: the game was loaded, so nothing is moved or paid; o.now: the mod stops.
function finish(c, text, o)
  if case ~= c then return end
  o = o or {}
  case = nil
  closePanels(c)
  vh.task_line("hospital")
  vh.emit("guide_off", {from = "Hospital"})
  if c.mark then vh.marker_remove(c.mark) c.mark = nil end
  bright(c)
  crews.unboard()
  local p, u = me(), c.unit
  c.unit = nil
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
      vh.note{kind = "receipt", title = c.h.name, text = how, amount = "$" .. sum}
    end
  end
  if u and not out then crews.over(u, text or "done") end
  crewCount(false)
  if not c.quiet then tell(c, "over") end
  last = text or last
  log("over in state " .. tostring(c.state) .. ": " .. tostring(text or "done"))
  if text and not o.silent then say(text) end
end
local function onlyMine(c, fn) return function(...) if case == c then return fn(...) end end end
-- A question of the case. When another panel is in the way it is asked again a moment later, and given up after half a minute.
local function ask(c, o, fn, tried)
  o.on_answer = onlyMine(c, function(id, why) c.panel = nil fn(id, why) end)
  c.panel = vh.decide(o)
  if c.panel then return end
  if (tried or 0) >= 15 then return fn(nil, "unseen") end
  vh.after(2000, onlyMine(c, function() ask(c, o, fn, (tried or 0) + 1) end))
end

-- ---------------------------------------------------------------------------------------------------- the way without a ride
function travel(c, minutes, done)                -- in the dark to the entrance; done(ok) while it is still dark
  c.state, c.since, c.dark = "dark", vh.ticks(), true
  if c.lying then tell(c, "dark") end
  closePanels(c)
  vh.task_line("hospital")
  vh.after(0, function()
    local ped = me()
    if case ~= c or not ped then return end
    local back = S.pos(ped)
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
    local s = spots[c.h.id]
    rooms.put(ped, s and {x = s.x, y = s.y, z = s.z + 1.0} or {x = c.h.x, y = c.h.y, z = c.h.z + 1.0}, s and s.h)
    if not rooms.ground(ped, on) then return end
    for _ = 1, 8 do                              -- far away the game does not know the roads there
      s = entrance(c.h)
      if s then break end
      if not on(600) then return end
    end
    if s then
      for _ = 1, 2 do
        rooms.put(ped, {x = s.x - math.sin(s.h) * 2, y = s.y + math.cos(s.h) * 2, z = s.z + 1.0}, s.h + math.pi)      -- in front of the doctor
        if not rooms.ground(ped, on) then return end
      end
      if minutes > 0 then passTime(minutes) end
    else
      log("no road is known at " .. c.h.name .. ": back where you were")
      rooms.put(ped, back)
      if not rooms.ground(ped, on) then return end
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
local function remember(c)
  if not c.ped or not S.there(c.ped) then return end
  local name = NAMES[(count + #helped) % #NAMES + 1]
  table.insert(helped, 1, {key = S.keep(c.ped), name = name, id = c.h.id, day = S.day()})
  while #helped > 5 do table.remove(helped) end
  put("helped", helped)
  vh.emit("known_add", {from = ID, who = tostring(c.ped), name = name, model = helped[1].key, note = "you got them to a hospital"})
  return name
end
local function rescued(c)                        -- they are in good hands: what the city hears of it, and what is said
  if c.rescue then return end
  c.rescue = true
  local name = remember(c) or "The patient"
  S.deed("rescue", {points = 4, seen = "witness", who = tostring(c.ped)})
  S.news("Somebody hurt was brought to " .. c.h.name .. " in time", {kind = "people"})
  count = put("count", count + 1)
  return name
end
local function visitor(h)                        -- who of them is still here: the same day and three more
  for _, q in ipairs(helped) do if q.id == h.id and S.day() - (tonumber(q.day) or 0) <= 3 and not q.seen then return q end end
end
local function seeVisitor(h, q)
  q.seen = true
  put("helped", helped)
  vh.talk{name = q.name, text = "You came! They say I will be out in a few days. Without you I would still be lying there.", level = 4, seconds = 30,
    options = {{id = "glad", text = "I am glad you are better."}, {id = "care", text = "Look after yourself."}},
    on_answer = function()
      S.deed("visit", {points = 1, seen = "witness"})
      vh.emit("calm", {by = 0.15})
      log("visited " .. q.name .. " at " .. h.name)
    end}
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
    note = c.who == "player" and "First aid and the ride: $" .. price("aid") + price("ride") .. ". " .. (hasEconomy() and "A health insurance pays its part." or "What your wallet does not have is written off.") or "It costs you nothing.",
    options = options, confirm = "Choose", cancel = c.who == "player" and "Stay here" or "Without me", seconds = 45},
    function(id) c.way = id or (c.who == "player" and "stay" or "alone") end)
end
-- What the medics do at the place, four times a second.
local function work(c)
  return function(u, now, dt)
    if case ~= c then return "home" end
    local p, ped = victim(c), me()
    if not p or not S.alive(p) or not ped then c.unit = nil finish(c, c.who == "person" and "they are beyond help. You did what you could" or nil) return "home" end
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
        tell(c, "loading")
        if c.who == "person" then
          vh.emit("aid_taken", {who = tostring(p)})
          n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
        end
      end
      if not c.knelt then
        c.knelt = now
        for i = 1, #u.crew do crews.face(u, i, p) end
      elseif not c.down and now - c.knelt > 1200 then
        c.down = true
        if not carOf(p) then crews.kneel(u, lead, true) end
      end
      local moves = speed(p) > 1.5 and not lying(p)
      if moves or carOf(p) then return lineOf(c, carOf(p) and (c.lying and "The medics get you out of the car" or "Get out of the car") or "Stand still", nil, {warn = true}) end
      c.care = c.care + dt
      lineOf(c, "The medics look after " .. (c.who == "player" and "you" or "them"), nil, {progress = math.min(1, c.care / CARE_TIME)})
      if c.care < CARE_TIME then return end
      c.cared = true
      if c.who == "player" then
        vh.emit("ambulance", {})                 -- Injuries dresses the wounds
        healTo(p, 0.6)
        add(c, "first aid", price("aid"))
      else healTo(p, 0.8) end
      for i = 1, #u.crew do crews.kneel(u, i) end
      log(string.format("%s looked after, health %d of %d", c.who, life(p)))
      return
    end
    -- then the way
    if c.lying then c.way = c.way or "ride" end
    if c.who == "player" and not c.way then
      if c.state ~= "choice" then c.state = "choice" askWay(c, u) end
      return lineOf(c, "The medics wait for you")
    end
    if c.way == "stay" then c.unit = nil finish(c, "the medics leave you here. Take it easy") return "home" end
    if c.who == "player" and c.way == "now" then c.unit = u bring(c) return "home" end
    if not c.seat then
      c.state, c.seat = "boarding", {who = c.who == "player" and "you" or "the patient", lift = c.lying or c.who == "person" and lying(p)}
      if c.seat.lift then
        c.dark, c.liftAt = true, now
        if c.lying then tell(c, "lifting") end
        vh.dim(1, 400, c.lying and "The medics lift you into the ambulance" or "The medics lift them into the ambulance")
      end
    end
    if c.liftAt and now - c.liftAt < 700 then return end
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
    if not unit.sent then unit.sent = now crews.siren(unit, c.hurt >= 60 and "loud" or "quiet") crews.go(unit, entrance(h) or h) end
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
      c.to = entrance(c.h) and crews.road(entrance(c.h), 60) or nil
      c.rough, c.to = c.to == nil, c.to or c.h
      c.len = math.max(1, S.far(here, c.to))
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
      local s = entrance(c.h)
      local r = s and crews.road(s, 60)
      if r then c.to, c.rough = r, false crews.go(u, r) end
    end
    local step, left = S.far(here, c.at), S.far(here, c.to)
    if step < 40 then c.driven = c.driven + step end
    c.at = here
    if speed(u.car) > 1 then c.moved, c.stood = c.moved or now, nil else c.stood = c.stood or now end
    if not c.best or left < c.best - 10 then c.best, c.bestAt = left, now end
    lineOf(c, c.who == "player" and TALK[math.min(#TALK, (now - c.since) // 25000 + 1)] or "To " .. c.h.name, distText(left), {progress = math.max(0, math.min(1, 1 - left / c.len))})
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
    if not c.expected and left < 130 then c.expected = true doctor(c, function() end) end      -- standing there before you can see the place
    local stuck = not c.moved and now - c.since > START_MOST and "it does not drive off" or c.stood and now - c.stood > STAND_MOST and "it stands" or now - c.bestAt > NO_NEARER and "no nearer for four minutes" or
      now - c.since > RIDE_MOST and "it takes too long"
    if stuck then log("the ride is cut short: " .. stuck) return bring(c) end
    if c.stood and now - c.stood > 12000 and now - (c.again or 0) > 12000 then c.again = now crews.go(u, c.to) end
  end
end
local function lost(c)                           -- crew.lua's last word: the vehicle, its driver or the medics are gone
  return function(why)
    if case ~= c or not c.unit then return end
    if c.state == "coming" then return noWay(c, why) end
    c.unit = nil
    finish(c, "the ambulance is lost: " .. tostring(why))
  end
end
local function send(c)
  c.unit = crews.send{name = "Ambulance", cars = CARS, people = MEDICS, work = work(c), aboard = aboard(c), ended = lost(c),
    goal = function() local p = case == c and victim(c) return p and S.alive(p) and S.pos(p) or nil end,
    place = function() local p = case == c and victim(c) if p and S.alive(p) then return S.pos(p), p end end}
  crewCount(true)
end

-- ---------------------------------------------------------------------------------------------------- calling it
local function whyNot(o)                         -- why nobody can come, or nil
  local p = me()
  if not p or not S.alive(p) or vh.paused() then return "Not now" end
  if case then return "Somebody is being looked after already" end
  if o.who ~= "none" and crews.busy() then return "The ambulance is still busy" end
  if mission() then return "Not in a mission" end
  if stars() > 0 then return "Not while the police are after you" end
  if #HOSPITALS == 0 then return "No hospital is known" end
  if within and o.who ~= "none" then return "You are in the hospital" end
  if custodyAt and vh.ticks() - custodyAt < 5000 then return "Not in prison" end
  if o.who == "player" then
    if n("ENTITY::IS_ENTITY_IN_WATER", p) then return "Get out of the water first" end
    if hurtOf(p) < 2 and woundCount() == 0 and not o.id then return "You are not hurt" end
  end
end
local function call(o)                           -- {who, ped, id = the asker's, hurt}: -> the case, or nil and why
  local no = whyNot(o)
  if no then return nil, no end
  local p = o.who == "player" and me() or o.ped
  local h, d = nearest(S.pos(p))
  local c = {id = o.id or ID .. "-" .. vh.ticks(), keep = type(o.id) == "string" and o.id:find("^injuries") ~= nil, who = o.who, ped = p, lying = o.lying, hurt = tonumber(o.hurt) or hurtOf(p), h = h, state = "coming", start = vh.ticks(), items = {}}
  case = c
  tell(c, "coming")
  log(string.format("an ambulance for %s, hurt %d %%, to %s, %.0f m", c.who, c.hurt, h.name, d))
  if cfg.real and crews.can() then
    send(c)
    if c.lying then return c end
    say(c.who == "player" and "an ambulance is on its way. Stay where you are" or "an ambulance is on its way. Stay with them")
  else vh.after(1500, onlyMine(c, function() noWay(c, "real ambulances are off") end)) end
  return c
end
local function find(who)                         -- the person behind the text: each mod gets objects of its own
  for _, p in ipairs(vh.nearby_people(120, 48)) do if tostring(p) == who then return p end end
end
vh.on("hospital_ask", function(_, v)
  if type(v) ~= "table" or v.id == nil then return end
  local o = {id = v.id, who = v.who == "person" and "person" or "player", hurt = v.hurt, lying = v.lying == true and v.who ~= "person"}
  if o.who == "person" then
    o.ped = find(tostring(v.ped))
    if not o.ped or not S.alive(o.ped) or vh.has("story_person") and vh.story_person(o.ped) then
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
function doctor(c, fn)                           -- the one outside, or another one: then fn(q or nil)
  if outside and outside.h == c.h and outside.doctor and not outside.doctor.over then return fn(outside.doctor) end
  local s = entrance(c.h)
  if not s then return fn(nil) end
  vh.after(0, function()
    local q, why = S.person{model = DOCTORS[1], at = s, heading = s.h, pose = "clipboard", name = c.h.doctor, guest = true, stay = 240000}
    if not q then log("no doctor outside: " .. tostring(why)) end
    if case ~= c then S.leave(q, "nobody waits any more") return end
    if outside and outside.h == c.h then outside.doctor = q end
    fn(q)
  end)
end
local function takeIn(c)                         -- the doctor walks somebody you brought towards the building
  local name = rescued(c) or "The patient"
  doctor(c, function(q)
    if case ~= c then return end
    local p = c.ped
    if S.alive(p) then
      healTo(p, 1.0)
      n("TASK::TASK_GO_TO_COORD_ANY_MEANS", p, {x = c.h.x, y = c.h.y, z = c.h.z}, 1.0, nil, false, 0, -1.0)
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
function arrive(c, how)                          -- at the entrance, on your feet
  log("at " .. c.h.name .. ", " .. how)
  tell(c, "arrived")
  c.state, c.since = "visit", vh.ticks()
  if c.mark then vh.marker_remove(c.mark) c.mark = nil end
  vh.emit("guide_off", {from = "Hospital"})
  if c.unit then local u = c.unit c.unit = nil crews.over(u, "it has brought somebody") crewCount(false) end
  if c.who == "person" then return takeIn(c) end
  doctor(c, function(q)
    if q and me() then n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", q.ped, me(), 1500, 0.0, 0.0, 0.0) end
    vh.after(1200, onlyMine(c, function() visit(c) end))
  end)
end

-- ---------------------------------------------------------------------------------------------------- with the doctor
local FOUND = {{15, "Bruises, nothing worse"}, {45, "Cuts and a sprain"}, {75, "Deep cuts, and you lost blood"}, {101, "You lost a lot of blood. It was close"}}
local function finding(hurt) for _, f in ipairs(FOUND) do if hurt < f[1] then return f[2] end end end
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
  if v.exam and not v.care then
    started = put("started", {day = S.day(), exam = v.exam, hurt = c.hurt})
    text = "you leave. The examination counts for two more days, at any hospital"
  elseif v.care then started = put("started", nil) end
  local sum = sumOf(c)
  if sum > 0 then
    local rows = {}
    for i, it in ipairs(c.items) do rows[i] = {it[1], it[2]} end
    report = put("report", {place = c.h.name, doctor = c.h.doctor, day = S.day(), text = v.care and finding(c.hurt) or "Not treated yet", sum = sum, rows = rows})
  end
  if v.care then
    c.paid = c.keep                              -- asked by Injuries: it heals its wounds and sends the bill
    tell(c, "treated", sum, v.care ~= "rest" and v.care or nil)
  end
  finish(c, text or "all the best. It is " .. hhmm(clock()))
end
function visit(c, how)                           -- the next question, by what was done already
  c.state, c.v = "visit", c.v or {}
  local v, h = c.v, c.h
  if how == "leave" then return leave(c) end
  if not v.exam and started and S.day() - (tonumber(started.day) or 0) <= 2 then
    v.exam, c.hurt = started.exam, math.max(c.hurt, tonumber(started.hurt) or 0)
  end
  local pays = hasEconomy() and "A health insurance pays its part of the bill." or "What your wallet does not have is written off."
  if not v.exam then
    return ask(c, {title = h.name, text = h.doctor .. ": Good that you are here. Let me see what it is.", note = pays, confirm = "Choose", cancel = "Leave",
      options = {{id = "look", text = "A quick look, 15 minutes", right = "$" .. price("look")}, {id = "xray", text = "With an X-ray, 45 minutes", right = "$" .. price("xray")}}},
      function(id)
        if not id then return leave(c, "you leave without being examined") end
        add(c, id == "look" and "examination" or "examination with an X-ray", price(id))
        room(c, "The doctor examines you", id == "look" and 15 or 45, function() v.exam = id end)
      end)
  end
  if not v.care then
    local sure = v.exam == "xray"
    local worst = c.hurt >= 60 or woundCount() > 1
    return ask(c, {title = h.name, text = h.doctor .. ": " .. finding(c.hurt) .. ". " .. (sure and "The X-ray shows nothing else." or "I may have missed something without an X-ray.") .. (worst and " I would keep you here." or ""),
      note = sure and "A full treatment brings you back to full health. " .. pays or "Without an X-ray a treatment brings you to 85 % at most. " .. pays, confirm = "Choose", cancel = "Leave",
      options = {{id = "dress", text = "Dressings and painkillers, 20 minutes", right = "$" .. price("dress")}, {id = "full", text = "Full treatment, 90 minutes", right = "$" .. price("full")},
        {id = "night", text = "Full treatment and a night in bed", right = "$" .. price("night")}}},
      function(id)
        if not id then return leave(c) end
        local minutes = id == "dress" and 20 or id == "full" and 90 or math.max(360, (480 - clock()) % 1440)      -- until eight in the morning, six hours at least
        add(c, id == "dress" and "dressings" or id == "full" and "treatment" or "treatment and a night in bed", price(id))
        room(c, id == "night" and "A night in the hospital" or "The doctor treats you", minutes, function(ped)
          v.care = id
          vh.emit("ambulance", {})               -- Injuries: every wound is dressed and splinted
          healTo(ped, id == "dress" and (sure and 0.75 or 0.6) or id == "night" and 1.0 or sure and 1.0 or 0.85)
          if id == "night" then
            vh.emit("slept", {hours = minutes / 60, good = 1, place = "hospital"})
            vh.emit("medicine", {cold = 999})
            vh.emit("calm", {by = 0.4})
          end
          log(string.format("treated: %s, %d minutes, health %d of %d", id, minutes, life(ped)))
        end)
      end)
  end
  if not v.home then
    v.home = true
    return ask(c, {title = h.name, text = h.doctor .. ": That will heal. Do you need anything else?", confirm = "Choose", cancel = "Leave",
      options = {{id = "go", text = "No, thank you"}, {id = "medicine", text = "Medicine to take home", right = "$" .. price("medicine")}, not c.keep and {id = "check", text = "A check-up in two days", right = "free"} or nil}},
      function(id)
        if id == "medicine" then
          add(c, "medicine", price("medicine"))
          vh.emit("medicine", {cold = 48})
        elseif id == "check" then
          checkup = put("checkup", {id = h.id, day = S.day() + 2, hour = 10})
          tellCheckup()
        end
        leave(c, id == "check" and "the check-up is in two days from 08:00, free. Miss it and nothing is lost" or nil)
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
local function goOut(now)                        -- back to the entrance, from wherever rooms.lua brought you
  local w = within
  if not w then return end
  within = nil
  if w.prompt then vh.note_close(w.prompt) end
  if w.doctor then S.leave(w.doctor, "you go", "now") end
  local ped = me()
  if not ped or not S.alive(ped) then return end
  if now then n("ENTITY::FREEZE_ENTITY_POSITION", ped, false) rooms.put(ped, w.back) return end
  vh.after(0, function()
    local function on(ms) vh.wait(ms) return me() == ped and S.alive(ped) end
    vh.dim(1, 500, w.h.name)
    if on(700) then
      n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
      rooms.put(ped, w.back)
      rooms.ground(ped, on)
    end
    if S.there(ped) then n("ENTITY::FREEZE_ENTITY_POSITION", ped, false) end
    vh.dim(0, 700)
  end)
end
local noRooms = {}                               -- hospitals where nothing was found since the start
local function goIn(h)                           -- in testing: into the rooms the data knows, if a floor is there
  local ped = me()
  if within or case or not ped or not rooms.rooms[h.id] then return end
  if carOf(ped) then return say("get out of the car first") end
  local w = {h = h, back = S.pos(ped)}
  within = w
  vh.after(0, function()
    local function on(ms) vh.wait(ms) return within == w and me() == ped and S.alive(ped) end
    vh.dim(1, 600, h.name)
    if not on(800) then return vh.dim(0, 500) end
    local at, piece = rooms.find(ped, h.id, on, 22000)
    if within ~= w then vh.dim(0, 500) return end
    if S.there(ped) then n("ENTITY::FREEZE_ENTITY_POSITION", ped, false) end
    if not at then
      noRooms[h.id] = true
      log("no floor was found in the rooms of " .. h.name)
      goOut()
      return say("no way in was found here. The doctor sees you outside")
    end
    log(string.format("inside %s, %s: %.1f, %.1f, %.1f", h.name, piece.name, at.x, at.y, at.z))
    vh.dim(0, 800)
    w.prompt = vh.prompt{text = "Leave the hospital", on_use = function() if within == w and not case then goOut() end end}
    local a = n("ENTITY::GET_ENTITY_HEADING", ped) or 0
    w.doctor = S.person{model = DOCTORS[2], at = {x = at.x - math.sin(a) * 2, y = at.y + math.cos(a) * 2, z = at.z}, heading = a + math.pi, pose = "tablet", name = h.doctor, text = "Talk to the doctor", guest = true,
      on_use = function() if case then return end local c = hurtOf(ped) > 1 and visitHere(h) if c then visit(c) else say("you are not hurt") end end}
  end)
end
local doorPanel
local function door(h)                           -- what do you need?
  if case or doorPanel then return end
  local ped = me()
  if not ped or not S.free() then return say("not now") end
  local q, options = visitor(h), {}
  local hurt = hurtOf(ped) > 1 or woundCount() > 0
  options[1] = {id = "doctor", text = started and S.day() - (tonumber(started.day) or 0) <= 2 and "Go on with your treatment" or "See the doctor", why = not hurt and "You are not hurt" or nil}
  if checkup and checkup.id == h.id and S.minute() >= checkup.day * 1440 + 480 then options[#options + 1] = {id = "check", text = "Your check-up", right = "free"} end
  if q then options[#options + 1] = {id = "visit", text = "Visit " .. q.name} end
  options[#options + 1] = {id = "medicine", text = "Medicine to take home", right = "$" .. price("medicine")}
  if cfg.inside and rooms.rooms[h.id] and not noRooms[h.id] then options[#options + 1] = {id = "inside", text = "Go inside (in testing)"} end
  doorPanel = vh.decide{title = h.name, text = h.doctor .. ": What can we do for you?", options = options, confirm = "Choose", cancel = "Nothing", seconds = 60, on_answer = function(id)
    doorPanel = nil
    if id == "doctor" then
      local c = visitHere(h)
      if c then visit(c) end
    elseif id == "check" then
      checkup = put("checkup", nil)
      S.undate("checkup")
      healTo(me(), 1.0)
      say("the check-up looks good. Full health, nothing to pay")
    elseif id == "visit" then seeVisitor(h, q)
    elseif id == "medicine" then
      vh.emit("medicine", {cold = 48})
      vh.note{kind = "receipt", title = h.name, text = charge(h.name, "medicine", price("medicine")), amount = "$" .. price("medicine")}
    elseif id == "inside" then goIn(h) end
  end}
end

-- People outside while you are near: the doctor at the entrance, and by day a patient a few steps on. Never before your eyes from close by.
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
  for _, k in ipairs({"doctor", "patient"}) do if o[k] then S.leave(o[k], "you are gone", how) end end
end
local function openDoor(o)
  if o.prompt or not o.s then return end
  o.prompt = vh.prompt{text = "Talk to the doctor", at = {x = o.s.x, y = o.s.y, z = o.s.z + 1.0}, radius = NEAR_DOOR, on_use = function() if outside == o then door(o.h) end end}
end
local function populate(o)                       -- in a timer: the game takes a moment for each of them
  local h, s = o.h, o.s
  o.tries, o.at = o.tries + 1, vh.ticks()
  vh.after(0, function()
    if outside ~= o or o.doctor then return end
    local q, why = S.person{model = DOCTORS[#h.name % 2 + 1], at = s, heading = s.h, pose = "clipboard", name = h.doctor}
    if outside ~= o then S.leave(q, "you are gone", "now") return end
    o.doctor = q
    log("a doctor outside " .. h.name .. ": " .. (q and "there" or tostring(why)))
    local hour = S.hour()
    if not q or hour < 8 or hour >= 21 then return end
    vh.wait(1200)
    if outside ~= o or S.room() < 1 then return end
    local a, known = s.h, visitor(h)
    local at = {x = s.x + math.cos(a) * 5, y = s.y + math.sin(a) * 5, z = s.z}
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
  if outside and (not h or outside.h ~= h or d > 110 or mission()) then clearOutside() end
  if not h or d > 90 then return end
  local s = entrance(h, at.z)
  if not s then return end
  if not outside and (case or S.free()) then outside = {h = h, s = s, tries = 0, at = -99999} end
  local o = outside
  if not o then return end
  if o.doctor and o.doctor.over then o.doctor = nil end
  if cfg.people and not o.doctor and not case and S.free() and o.tries < 3 and now - o.at > 8000 and S.room() > 0 and (d > 45 or not S.seen(s)) then populate(o) end
  if not case and not within and S.free() and not carOf(p) and d < 30 then openDoor(o) elseif o.prompt then vh.note_close(o.prompt) o.prompt = nil end
  if doorPanel and d > 12 then vh.note_close(doorPanel) doorPanel = nil end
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
    c.car, c.state, c.since, c.len = car, "car", vh.ticks(), math.max(1, S.far(S.pos(car), h))
    tell(c, "driving")
    c.mark = vh.marker_add(spots[h.id] or {x = h.x, y = h.y, z = h.z}, "objective")
    if c.mark then vh.marker_colour(c.mark, "green") vh.marker_name(c.mark, h.name) end
    lead(h)
  end)
end
local function drives(c, now, ped)               -- four times a second, while somebody sits in your car
  local p, car = c.ped, c.car
  if not S.alive(p) then return finish(c, "they are beyond help. You did what you could") end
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
  if d < 120 then entrance(h, here.z) end
  if h ~= c.h and d < 60 then c.h = h end        -- another one than planned is just as good
  local left = S.far(here, spots[c.h.id] or c.h)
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
  if cfg.others and not case and not within and S.free() and not carOf(p) then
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
  vh.call{name = "Hospital", text = "You are badly hurt. Shall an ambulance come?", yes = "Yes, please", no = "I manage", seconds = 20, on_answer = function(id) if id == "yes" then callForMe() end end}
end

-- ---------------------------------------------------------------------------------------------------- after dying
local died, billAt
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
local function wakeUp(d)
  for _ = 1, 60 do                               -- the game's own way back first
    if not away() then break end
    vh.wait(500)
  end
  if runs("injuries") then vh.wait(9000) end     -- it sends the bill and brings you to its clinic, when its switches say so
  local ped = me()
  if not ped or not S.alive(ped) or mission() or case or custodyAt and vh.ticks() - custodyAt < 5000 then return end
  local h = nearest(d)
  if not h then return end
  local paid = billAt and vh.ticks() - billAt < 20000
  local c = {id = ID .. "-" .. vh.ticks(), who = "player", ped = ped, hurt = 80, h = h, state = "visit", start = vh.ticks(), items = {}, v = {exam = "look", care = "rest", home = true}, quiet = true}
  if runs("injuries") then
    c.h = nearest(S.pos(ped))
    if S.far(S.pos(ped), spots[c.h.id] or c.h) > 120 then return log("after dying: Injuries left you where the game put you, no doctor here") end
    case = c
    return checkAfter(c)
  end
  case = c
  if not paid then
    add(c, "emergency room", price("room"))
    vh.emit("hospital_bill", {amount = price("room"), ours = true})      -- Hardcore leaves its own bill out then
  end
  log("after dying: to " .. h.name .. (paid and ", somebody else has sent a bill" or ""))
  travel(c, 60, function(ok)
    c.state = "visit"
    if not ok then return finish(c, "you wake up where they found you") end
    doctor(c, function() vh.after(2500, onlyMine(c, function() checkAfter(c) end)) end)
  end)
end
vh.on("player_died", function()
  local p = me()
  local at = p and S.pos(p)
  if within then local w = within within = nil if w.prompt then vh.note_close(w.prompt) end if w.doctor then S.leave(w.doctor, "you are down") end end
  if case then case.items = {} finish(case, "you are down", {silent = true}) end
  died = at and {x = at.x, y = at.y, session = session(), mission = mission(), custody = custodyAt ~= nil and vh.ticks() - custodyAt < 5000} or nil
end)
vh.on("player_spawned", function()
  local d = died
  died, tries, noRooms = nil, 0, {}
  if case then finish(case, "the game was loaded", {load = true, silent = true}) end
  crews.stop("the game was loaded")
  outside = nil                                  -- stage.lua has let its people go
  if within then if within.prompt then vh.note_close(within.prompt) end within = nil end
  for key in pairs(found) do dropFound(key) end
  if d and cfg.wake and not d.mission and not d.custody and d.session == session() then vh.after(0, function() wakeUp(d) end) end
end)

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
    if mission() then finish(c, "a mission begins. Nothing is lost")
    elseif stars() > 0 and c.state ~= "dark" and c.state ~= "visit" then finish(c, "the police are after you. The medics leave")
    elseif c.state == "dark" and now - c.since > 90000 then finish(c, "the way there broke off")
    elseif c.state == "visit" and c.panel and not c.dark and not within and spots[c.h.id] and S.far(S.pos(p), spots[c.h.id]) > 60 then      -- you walk away from the question
      closePanels(c)
      visit(c, "leave")
    elseif c.state == "coming" then
      local u = c.unit
      if c.who == "person" and not S.alive(c.ped) then finish(c, "they are beyond help. You did what you could")
      elseif c.who == "person" and S.far(S.pos(p), S.pos(c.ped)) > 150 then finish(c, "you left. The ambulance turns back")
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
  if now < nextLook then return end
  nextLook = now + 1000
  place(cfg.marks and not runs("injuries"))
  if not S.alive(p) then return end
  lookOutside(p, now)
  lookAround(p, now)
  offer(p, now)
  if within and not case and S.far(S.pos(p), within.back) > 260 then      -- found a way out on their own
    if within.prompt then vh.note_close(within.prompt) end
    if within.doctor then S.leave(within.doctor, "you are gone") end
    within = nil
  end
end)
vh.on_stop(function()
  if case then finish(case, "switched off", {now = true, silent = true}) end
  -- On 2026-12-24 the part went off while you were getting out: nobody finished it, and you sat in the standing ambulance for good.
  if leaving then outAtOnce(leaving) leaving = nil end
  crews.stop("switched off")
  for c in pairs(handed) do letGo(c, true) end
  if within then goOut(true) end
  clearOutside()
  vh.task_line("hospital")
end)

-- ---------------------------------------------------------------------------------------------------- what the others show
vh.on("places_ask", function()
  if runs("injuries") then return end            -- the same thirteen, as its clinics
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
  if type(report) ~= "table" then return end
  local items = {{kind = "card", text = "Discharge letter", sub = tostring(report.place), right = "$" .. math.floor(tonumber(report.sum) or 0), fields = {{"Doctor", tostring(report.doctor)}, {"Findings", tostring(report.text)}}}}
  for _, r in ipairs(type(report.rows) == "table" and report.rows or {}) do items[#items + 1] = {text = tostring(r[1]), right = "$" .. math.floor(tonumber(r[2]) or 0), tone = "quiet"} end
  items[#items + 1] = {kind = "text", text = "Full prices, before a health insurance pays its part."}
  vh.emit("docs", {from = ID, list = {{id = "letter", group = "Health", name = "Discharge letter", sub = tostring(report.place), items = items}}})
end)

-- ---------------------------------------------------------------------------------------------------- the page
local STATES = {coming = "the ambulance is on its way", care = "the medics are at work", choice = "the medics wait for your answer", boarding = "getting in", riding = "on the way to the hospital", there = "getting out", dark = "on the way to the hospital",
  visit = "with the doctor", lift = "getting into your car", car = "in your car, on the way to the hospital", getsout = "getting out"}
local page = vh.page("Hospital")
page:section("Now")
page:status("Right now", function() return case and STATES[case.state] or within and "you are inside" or last end)
page:status("Nearest hospital", function() local h, d = near() return h and h.name .. ", " .. distText(d) or "-" end)
page:status("People you got there", function() return count end)
page:status("Check-up", function() local h = checkup and BY[checkup.id] return h and h.name .. (S.minute() >= checkup.day * 1440 + 480 and ": they expect you, free" or ": in " .. checkup.day - S.day() .. " days, free") or "none" end)
page:section("What to do")
page:action("Call an ambulance", callForMe)
page:help("In testing. A driver and two medics come to you, look after you and take you to the nearest hospital. Ride with them, or be there at once. $90 for first aid and $130 for the ride at normal prices. Needs SETTINGS > Labs > experimental spawning; without it you are brought there in the dark.")
page:action("Lead me to the nearest hospital", function() local h = near() if h then lead(h) else say("no hospital is known") end end)
page:help("Thirteen hospitals, open day and night. Outside the entrance stands a doctor: talk to them.")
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
    {id = "others", label = "Help for others", default = true, help = "Somebody lies hurt in front of you: a prompt. With Injuries on, bandage them first."},
    {id = "offer", label = "Offer an ambulance when it is bad", default = true, help = "Under a quarter of your health. Only when Injuries, City services and Hardcore are off: they ask by themselves."},
    {id = "people", label = "People outside the hospitals", default = true, help = "In testing. A doctor, and by day a patient, while you are near. Needs experimental spawning. Off: the place to talk stays."},
    {id = "marks", label = "Hospitals on the map", default = true, help = "Thirteen red markers. With Injuries on, its clinics are the same places, so these stay away."},
    {id = "inside", label = "Go inside", default = false, help = "In testing. Only Vice City Hospital and St. Vitus have rooms in the game's data, and nobody has seen yet whether you can stand in them. When no floor is found you are back at the entrance."},
    {id = "wake", label = "Wake up in hospital after dying", default = false, help = "In testing. The game brings you back as always. Then you are taken to the nearest hospital: $300, and a short check. Not in missions, not in prison. With Injuries on, its own bill and way stay, only the check is added."},
  }, function(id, value)
    if id == "marks" then tries = 0 if not value then place(false) end end
    if id == "people" and not value then clearOutside() end
    if id == "inside" and not value and within then goOut() end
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
