-- City services: the public side of the city, as an app on the phone (City) and on the mod's page. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0).
-- In testing.
--   ambulance       called, a real one drives to you: two paramedics get out, look after you and drive off again (crew.lua). When none can
--                   be placed (experimental spawning is off, no road) or it does not get through, the picture goes dark for a moment
--                   instead, as before. With Injuries they offer to take you on to the clinic (events "clinic_take", "clinic_done")
--                   Injuries does the healing (event "ambulance", its answer is "ambulance_done"); without it your health is filled.
--                   Paid only when it has helped: a bill of the kind "medical" to Economy (event "bill"), else out of the wallet
--   fire service    fire.lua: a fire engine with its crew comes to a fire near you
--   a scene         incident.lua: police, fire service and medics at one place, in the right order, for whatever mod asks (events
--                   "incident_open", "incident_state", "incident_done", "incident_take", "incident_over", "duty_role")
--   your car       carhelp.lua: a mechanic or a tow truck from the City app; tow.lua: a tow truck that takes a car with it, to a garage or home, and
--                   clears the road after an accident (hook.lua: how it hangs there, truck.lua: which vehicle comes); bystander.lua: passers-by who call for help
--   emergency call  emergency.lua: you call them for somebody else; who comes depends on what you say
--   vehicles        service.lua: a tow truck, a mechanic, a delivery, a collector, a patrol car or an ambulance with its crew, for whatever mod
--                   asks (events "service_ask", "service_state", "service_done")
--   patrol car      patrol.lua: fetches somebody who was arrested (events "suspect_ready", "suspect_state", "suspect_drop")
--   your arrest     ownarrest.lua: it fetches you, when you gave yourself up to Police Supremacy (events "own_arrest", "own_arrest_state",
--                   "own_arrest_end", "own_arrest_stop")
--   bus and rail    the stations of Map markers (event "place_find"), from one within 120 m to any other. The next departure is every ten
--                   minutes of the clock. Dark, at the road beside the other station, light, and the clock has moved on by the ride
--                   With bus.lua a real bus drives you there, and the dark way is what it falls back to
--   report a crime  report.lua: a patrol car comes, the officer asks, the result is in the mail the next day; a false report costs
--   counters        counter.lua: somebody stands outside an open office; you take a number. Lost property is handled there
--   town.lua        what the clerks do: your address, passes, permits, a new name, the register (desk.lua), all letters (post.lua: events
--                   "letter", "letter_answer"), the town meeting every ten days (meeting.lua: event "town_rule")
--   offices         opening hours by the clock, closed on the holidays of City rhythm, the way there (event "guide_to"), and the app that does the same (vh.phone_open)
--   notices         only what the game and the other parts say now: rain, bills, points, food and drink, wounds
-- The wallet knows whole dollars and a fare can be half of one: the change stays on a travel card of this mod.
-- Badly hurt people, and you when a clinic is needed, are handed on to the part Hospital ("hospital_ask"), when it takes them.

local ID = "city-services"
local AMBULANCE, WAIT, PATIENCE, NEAR_CALL = 220, {15, 30}, 90, 40    -- dollars; seconds; seconds they look for you; metres
local AT_STATION, EVERY, DAY_PASS = 120, 10, 10    -- metres; minutes between two departures; dollars
local BESIDE = 6                                  -- metres from the middle of the road
local pass = vh.store.get("pass", nil)            -- the day of a day pass, "month-day"
local change = vh.store.get("change", 0) == 1 and 1 or 0     -- half dollars on the travel card
local rides = tonumber(vh.store.get("rides", 0)) or 0
local TO_CLINIC = 120                             -- dollars: the way on to the clinic
local cfg = {real = true, ask = true, fire = true, patrol = true, crews = true, report = true, inside = true, counter = true, bus = true, post = true, meeting = true, holidays = true, incident = true, helpcall = true, account = false, alarmbill = true}      -- the page's settings
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)

local function n(name, ...) return vh.native(name, ...) end
local function me() local p = n("PLAYER::PLAYER_PED_ID"); return p and p ~= 0 and p or nil end
local function posOf(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
local function log(text) vh.log("city: " .. text) end
local function say(text) vh.notify("City: " .. text) end
local function clock() return (n("CLOCK::GET_CLOCK_HOURS") or 0) * 60 + (n("CLOCK::GET_CLOCK_MINUTES") or 0) end
local function hhmm(m) m = m % 1440; return string.format("%02d:%02d", m // 60, m % 60) end
local function today() return (n("CLOCK::GET_CLOCK_MONTH") or 0) .. "-" .. (n("CLOCK::GET_CLOCK_DAY_OF_MONTH") or 0) end
local function distText(d)
  if vh.has("units") and vh.units() == "imperial" then return d < 320 and string.format("%d yd", d * 1.0936 // 1) or string.format("%.1f mi", d / 1609.344) end
  return d < 1000 and string.format("%d m", d // 1) or string.format("%.1f km", d / 1000)
end
local WAYS = {"North", "North-east", "East", "South-east", "South", "South-west", "West", "North-west"}
local function wayTo(a, b) return WAYS[math.floor(math.deg(math.atan(b.x - a.x, b.y - a.y)) / 45 + 0.5) % 8 + 1] end
-- The clock moves on by whole minutes, over midnight as well (as in Home and sleep).
local function passTime(minutes)
  local want = (clock() + minutes) % 1440
  n("CLOCK::ADD_TO_CLOCK_TIME", minutes // 60, minutes % 60, 0)
  local off = (clock() - want) % 1440
  if off > 3 and off < 1437 then
    log("ADD_TO_CLOCK_TIME was off by " .. off .. " minutes, set directly")
    n("CLOCK::SET_CLOCK_TIME", want // 60, want % 60, 0, false)
  end
end

local trip, amb                                   -- a ride: {ped, back, dollars, half}; an ambulance: {at, x, y, z, gone, here, unit, care}
local own                                         -- ownarrest.lua: your own arrest
local service, report, counter, bus               -- service.lua, report.lua, counter.lua, bus.lua
local incident, sos                               -- incident.lua: several services at one place; emergency.lua: you call them for somebody else
local crews = load(vh.read_file("crew.lua"), "=crew")()(vh, {n = n, log = log, approach = S.approach})
local function runs(part) return vh.better ~= nil and vh.better.running(part) == true end
local function mission() return vh.has("mission") and vh.mission() == true end
-- What the other parts say, and this one follows (in testing). "custody": Prison says it every three seconds while you serve a sentence, and nobody
-- of the city is called from a cell. "tone": how strict life is, chosen with Police Supremacy or Record and court; with "strict" the first
-- false alarm counts like the second.
local cellAt, tone = -99999, "relaxed"
vh.on("custody", function(_, v) if type(v) == "table" then cellAt = v.on == true and vh.ticks() or -99999 end end)
vh.on("tone", function(_, v) if type(v) == "table" and (v.value == "relaxed" or v.value == "serious" or v.value == "strict") then tone = v.value end end)
vh.after(3000, function() vh.emit("tone_ask", {from = ID}) end)
local function strict() return tone == "strict" end
local function busy()                             -- why nothing can be done now, or nil
  local ped = me()
  if not ped then return "Not now: the game is loading" end
  if n("ENTITY::IS_ENTITY_DEAD", ped) then return "Not while you are dead" end
  if trip then return "You are on the way" end
  if own and own.on() then return "Not while you are under arrest" end
  if vh.ticks() - cellAt < 5000 then return "Not while you serve a sentence" end
  if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) or 0) > 0 then return "Not while the police are after you" end
  if mission() then return "Not in a mission" end
end

-- ---------------------------------------------------------------------------------------------------- what the others say
local economy, economyAt = {}, -99999
vh.on("economy", function(_, v) economy, economyAt = type(v) == "table" and v or {}, vh.ticks() end)
local function hasEconomy() return vh.ticks() - economyAt < 10000 end
-- bills.lua: a bill Economy does not take goes through the wallet, else the account, and one the game refuses waits (in testing). A bill of
-- the city (kind "fine") is written down for the town hall when it is paid, with what was paid: that is what an objection can give back.
local finePaid                                    -- set where the town hall is loaded
local bills = load(vh.read_file("bills.lua"), "=bills")()(vh, ID, {economy = hasEconomy, minute = S.minute, kind = "medical",
  paid = function(b) if b.kind == "fine" and finePaid then finePaid(b) end end, account = function() return cfg.account == true end})
local lines, linesAsked = {}, -99999              -- "Body", "Wounds" ... -> {at, text}: their short answers to "day_ask"
vh.on("day_line", function(_, v) if type(v) == "table" and type(v.from) == "string" and type(v.text) == "string" then lines[v.from] = {at = vh.ticks(), text = v.text} end end)
local function lineOf(from) local l = lines[from]; return l and vh.ticks() - l.at < 15000 and l.text or nil end
local wounds, woundsAt = 0, -99999                -- Injuries tells it every few seconds while there are any
vh.on("wounds", function(_, v) wounds, woundsAt = type(v) == "table" and tonumber(v.count) or 0, vh.ticks() end)
local function hurt() return wounds > 0 and vh.ticks() - woundsAt < 8000 end
local roadsideAt = -99999                         -- Car care has its number in the contacts
vh.on("contacts", function(_, v)
  if type(v) ~= "table" or v.from ~= "car-care" or type(v.list) ~= "table" then return end
  for _, c in ipairs(v.list) do if type(c) == "table" and c.id == "service" then roadsideAt = vh.ticks() end end
end)

-- ---------------------------------------------------------------------------------------------------- places of Map markers
local stations, offices, foundAt, askedAt, firstAsk = {}, {}, -99999, -99999, nil
local function ask()                              -- while somebody looks at them
  local now = vh.ticks()
  if now - askedAt < 3000 then return end
  askedAt, firstAsk = now, firstAsk or now
  -- the stations have a kind of their own ("train") or are among "transport"; "stati": the longest names are cut off
  vh.emit("place_find", {["for"] = ID .. ".rail", kinds = {"train", "transport"}, words = {"stati"}, from = 0, to = 100000, most = 40})
  vh.emit("place_find", {["for"] = ID .. ".office", kinds = {"help"}, words = {"city hall", "town hall", "tax office", "police", "sheriff", "hospital", "medical", "health", "courthouse", "postal", "post office"}, from = 0, to = 100000, most = 40})
end
local function short(name) return #name > 24 and name:gsub("^Vice City ", ""):gsub(" Statio?n?$", "") or name end
vh.on("place_found", function(_, v)
  if type(v) ~= "table" or type(v.list) ~= "table" then return end
  local rail = v["for"] == ID .. ".rail"
  if not rail and v["for"] ~= ID .. ".office" then return end
  local list = {}
  for _, s in ipairs(v.list) do
    if type(s) == "table" and type(s.x) == "number" and type(s.y) == "number" and type(s.name) == "string" and (not rail or s.name:find("Stati")) then
      list[#list + 1] = {name = rail and short(s.name) or s.name, x = s.x, y = s.y, ground = tonumber(s.ground), key = string.format("%.0f_%.0f", s.x, s.y)}
    end
  end
  if rail then stations = list else offices = list end
  foundAt = vh.ticks()
end)
local function known() return vh.ticks() - foundAt < 60000 end
local function noPlaces() return firstAsk and vh.ticks() - firstAsk < 2500 and "Looking for places near you ..." or "Needs the part Map markers" end
local function nearest(list, words)               -- of those with one of the words in the name
  local ped, best, bestD = me(), nil, nil
  local p = ped and posOf(ped)
  for _, s in ipairs(p and list or {}) do
    local fits = not words
    for _, w in ipairs(words or {}) do fits = fits or s.name:find(w, 1, true) ~= nil end
    local d = fits and flat(p, s)
    if d and (not bestD or d < bestD) then best, bestD = s, d end
  end
  return best, bestD
end
local function lead(s)
  local ped = me()
  if ped then vh.emit("guide_to", {name = s.name, x = s.x, y = s.y, z = posOf(ped).z, from = "City"}) end
end

-- ---------------------------------------------------------------------------------------------------- bus and rail
local function dollars(half) return string.format(half % 2 == 0 and "$%d" or "$%d.50", half // 2) end
local function minutesFor(d) return clamp(math.ceil(d / 450) + 2, 3, 60) end
local function untilNext() return (EVERY - clock() % EVERY) % EVERY end
local town                                        -- town.lua: the clerks, what they do for you, the papers of the town hall
-- In half dollars: $2.50, and 50 cents for each km, $6 at most. The town meeting can halve it.
local function fare(d)
  local half = clamp(5 + (d / 1000 + 0.5) // 1 | 0, 5, 12)
  return town ~= nil and town.rule("fares") and (half + 1) // 2 or half
end
local function hasPass() return pass == today() or town ~= nil and town.hasPass() end
local function here()                             -- the station you stand at
  local s, d = nearest(stations)
  return s and d <= AT_STATION and s or nil, s, d
end
local function fareBack(t)
  if t.dollars > 0 then
    local ok = vh.cash_add(t.dollars) or vh.bank_add(t.dollars)
    if ok then vh.emit("untaxed", {from = ID, amount = t.dollars, what = "a ticket, money back", t = S.minute()}) end
    log("fare back: " .. t.dollars .. ", " .. tostring(ok))
  end
  change = t.change
  vh.store.set("change", change)
end
local function endTrip(back)                      -- on every way out: nobody stays in the dark or cannot move; BACK: to where it began
  local t = trip
  trip = nil
  if not t then return end
  if t.bus then                                   -- in the real bus, or waiting for it: you are where you are
    bus.stop()
    if back then fareBack(t) end
    return
  end
  if n("ENTITY::DOES_ENTITY_EXIST", t.ped) then
    if back and me() == t.ped and not n("ENTITY::IS_ENTITY_DEAD", t.ped) then n("ENTITY::SET_ENTITY_COORDS", t.ped, t.back, false, false, false, false, -1.0) end
    n("ENTITY::FREEZE_ENTITY_POSITION", t.ped, false)
  end
  vh.dim(0, 800)
  if back then fareBack(t) end
end
local function roadside(s, z)                     -- a place beside the road at a station: 6 m from its middle, towards the station
  local road = vh.road_near({x = s.x, y = s.y, z = z}, 150)
  if not road then return nil end
  local d = flat(road, s)
  if d > 150 then return nil end
  local off = d > 1 and math.min(BESIDE, d / 2) / d or 0
  return {x = road.x + (s.x - road.x) * off, y = road.y + (s.y - road.y) * off, z = road.z + 1.5}, road      -- the ground beside a road may be higher than the road
end
local function ride(to)
  local why = busy()
  local ped = me()
  if why then return say(why) end
  if amb then return say("the ambulance is on its way to you") end
  if not n("PED::IS_PED_ON_FOOT", ped) then return say("get out of the vehicle first") end
  if not vh.has("road_near") then return say("this needs a newer menu") end
  local from = here()
  if not from then return say("you are not at a station") end
  if from.key == to.key then return say("you are there already") end
  local d = flat(from, to)
  local half = hasPass() and 0 or fare(d)
  local pay = half > 0 and math.max(0, (half - change + 1) // 2) or 0
  if pay > 0 then
    local ok, no = vh.cash_take(pay)
    if not ok then return say("no ticket: " .. tostring(no)) end
    vh.emit("expense", {from = ID, what = "a ticket", sum = pay, t = S.minute()})
  end
  local late, way = untilNext(), minutesFor(d)
  local mine = {ped = ped, back = posOf(ped), dollars = pay, change = change}
  trip = mine
  change = change + pay * 2 - half
  vh.store.set("change", change)
  log(string.format("ride: %s to %s, %.0f m, %s, %d + %d minutes", from.name, to.name, d, dollars(half), late, way))
  local function receipt()
    rides = rides + 1
    vh.store.set("rides", rides)
    vh.note{kind = "receipt", title = to.name, text = "It is " .. hhmm(clock()) .. ". Mind the gap.", amount = half > 0 and "- " .. dollars(half) or nil}
  end
  local function dark() vh.after(0, function()
    -- True when the ride goes on after a wait: a load, a death or another character ends it.
    local function on(ms) vh.wait(ms); return trip == mine and me() == ped and not n("ENTITY::IS_ENTITY_DEAD", ped) end
    local function put(at)
      n("STREAMING::REQUEST_COLLISION_AT_COORD", at)
      n("ENTITY::SET_ENTITY_COORDS", ped, at, false, false, false, false, -1.0)
      n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
      for i = 1, 40 do
        if not on(200) then return false end
        if i > 2 and n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", ped) then return true end
      end
      log("the ground at " .. to.name .. " was not reported as loaded in 8 s")
      return true
    end
    vh.dim(1, 800, string.format("%s, %d minutes ...", to.name, way))
    if not on(900) then return trip == mine and endTrip(true) end
    local spot = roadside(to, to.ground or mine.back.z)
    if not spot then                              -- too far away for its roads to be known: go there first, high up
      if not put({x = to.x, y = to.y, z = (to.ground or 0) + 80.0}) then return trip == mine and endTrip(true) end
      for _ = 1, 24 do                            -- and even there it takes the game a while to know them (2026-12-25)
        spot = roadside(to, to.ground or 5.0)
        if spot then break end
        if not on(500) then return trip == mine and endTrip(true) end
      end
    end
    if not spot then
      endTrip(true)
      log("no road at " .. to.name)
      return say("this line does not run today. You get your money back")
    end
    if not put(spot) then return trip == mine and endTrip(true) end
    passTime(late + way)
    endTrip(false)
    local p = posOf(ped)
    log(string.format("arrived at %s: %.1f, %.1f, %.1f, %.0f m from the station, it is %s", to.name, p.x, p.y, p.z, flat(p, to), hhmm(clock())))
    receipt()
  end) end
  if not (cfg.bus and bus.can() and crews.reaches(posOf(ped), 90)) then return dark() end
  mine.bus = true
  say("the bus is on its way. Wait at the road")
  bus.start(ped, from, to, function(how, why)
    if trip ~= mine then return end
    if how == "dark" then                         -- no bus, or you skipped the rest: the short way
      if why ~= "skipped" then log("the real bus: " .. tostring(why)) end
      mine.bus, mine.back = nil, posOf(ped)
      return dark()
    end
    trip = nil
    if how == "arrived" then return receipt() end
    fareBack(mine)
    say("the bus drives on without you: " .. tostring(why) .. ". You get your money back")
  end)
end
local back = {pass = {has = function() return pass == today() end, undo = function() pass = nil; vh.store.set("pass", nil) end}}
local receipts = load(vh.read_file("receipts.lua"), "=receipts")()(vh, ID, S, back)      -- an older save gives the money back
local function buyPass(price)                     -- cheaper at the counter of an office
  price = price or DAY_PASS
  if hasPass() then return say("your day pass is good until midnight") end
  local why = busy()
  if why then return say(why) end
  local ok, no = vh.cash_take(price)
  if not ok then return say("no day pass: " .. tostring(no)) end
  vh.emit("expense", {from = ID, what = "a day pass", sum = price, t = S.minute()})
  pass = today()
  vh.store.set("pass", pass)
  receipts.bought("pass", price, "A day pass")
  log("day pass for " .. pass)
  say("your day pass is good until midnight")
end

-- ---------------------------------------------------------------------------------------------------- ambulance
local answered = false
vh.on("ambulance_done", function(_, v) answered = {needs = type(v) == "table" and tonumber(v.needs) or 0} end)
local function health() local p = me(); if not p then return 0, 1 end return n("ENTITY::GET_ENTITY_HEALTH", p) or 0, math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) or 1) end
local downAt = -99999                             -- the part Bleeding out: you lie on the ground, and somebody else has to call
vh.on("bleeding_out", function(_, v) if type(v) == "table" then downAt = v.down == true and vh.ticks() or -99999 end end)
local function noAmbulance()                      -- why it does not come, or nil
  if amb then return "It is on its way" end
  if vh.ticks() - downAt < 3000 then return "You lie on the ground: somebody else has to call" end
  local why = busy()
  if why then return why end
  local h, max = health()
  if not hurt() and h >= max * 0.98 then return "You are not hurt" end
end
local function chargeAmbulance()
  local how, paid, why = bills.charge("City ambulance", "emergency care", AMBULANCE)
  if how == "economy" then return "The bill of $" .. AMBULANCE .. " is in your bank." end
  if how == "wallet" then return "$" .. paid .. " paid." end
  if how == "account" then return "$" .. paid .. " paid from your account." end
  if how == "part" then return "$" .. paid .. " paid, the rest is written off." end
  if how == "waits" then return "The bill of $" .. AMBULANCE .. " waits: " .. tostring(why) .. "." end
  return "Nothing to pay this time."
end
local function endAmbulance(text)
  local a = amb
  if not a then return end
  if a.here then vh.dim(0, 600) end
  amb = nil
  vh.task_line("ambulance")
  if a.unit then crews.back(a.unit) end
  if text then log("ambulance: " .. text); say(text) end
end

-- On to the clinic: only when Injuries found wounds that need one.
local clinicAt
local function toClinic()
  local why = busy()
  if why then return say(why) end
  if not n("PED::IS_PED_ON_FOOT", me()) then return say("get out of the vehicle first") end
  clinicAt = vh.ticks()
  vh.emit("clinic_take", {from = "City ambulance", fee = TO_CLINIC})
end
vh.on("clinic_done", function(_, v)
  if not clinicAt then return end
  clinicAt = nil
  if type(v) ~= "table" or not v.ok then return say("the clinic takes nobody now") end
  passTime(90)
  log("at the clinic: " .. tostring(v.name) .. ", it is " .. hhmm(clock()))
  vh.note{kind = "receipt", title = tostring(v.name or "Clinic"), text = "You have been treated. It is " .. hhmm(clock()) .. ".", amount = tonumber(v.price) and "$" .. math.floor(v.price) or nil}
end)
-- The part Hospital takes people along in an ambulance of its own. It answers at once; nobody or "none" within a second: we do it as before.
local asks, askNo = {}, 0                         -- id -> the function that waits for the answer
local function hospital(v, answer)
  askNo = askNo + 1
  v.id, v.from = ID .. ":" .. askNo, ID
  asks[v.id] = answer
  vh.emit("hospital_ask", v)
  vh.after(1000, function() if asks[v.id] then asks[v.id] = nil; answer(false) end end)
end
vh.on("hospital_state", function(_, v)
  local answer = type(v) == "table" and asks[v.id]
  if not answer then return end
  asks[v.id] = nil
  log("hospital: " .. tostring(v.state) .. " for " .. tostring(v.id))
  answer(v.state ~= "none")
end)
local function offerClinic(left)
  if left < 1 or not vh.has("decide") then return end
  vh.after(2500, function()
    if amb or trip or busy() then return end
    local there = runs("hospital")
    vh.decide{title = "City ambulance", text = "Some of it needs a clinic. Shall we take you there?", note = "The clinic treats everything at once and sends its own bill.",
      options = {{id = "go", text = "Take me to the clinic", right = not there and "$" .. TO_CLINIC or nil}, {id = "stay", text = "I stay here"}}, confirm = "Choose", cancel = "Not now",
      on_answer = function(id)
        if id ~= "go" then return end
        local ped, h, max = me(), health()
        if not there or not ped then return toClinic() end
        hospital({who = "player", ped = tostring(ped), hurt = math.floor(clamp(100 - h / max * 100, 0, 100)), at = posOf(ped)}, function(taken) if not taken then toClinic() end end)
      end}
  end)
end
local function healed(before)                     -- what the paramedics did, and what it costs
  local left = answered and answered.needs or 0
  if not answered then                            -- no Injuries: nothing but your health to look after
    local _, max = health()
    n("ENTITY::SET_ENTITY_HEALTH", me(), max, nil, false, false)
  end
  local after, max = health()
  log(string.format("ambulance: health %d to %d of %d, %s, %s", before, after, max, answered and "by Injuries" or "filled", amb.unit and "a real crew" or "in the dark"))
  endAmbulance()
  vh.note{kind = "receipt", title = "City ambulance", text = "You are out of danger. " .. chargeAmbulance()}
  offerClinic(left)
end

-- A real ambulance: what the crew does when it has reached you.
local CARE_TIME, AWAY = 9, 7                      -- seconds; metres you may move before they follow you
local function care(u, now, dt)
  local mine, ped = amb, me()
  if not mine or mine.unit ~= u or not ped then return true end
  local lead = crews.alive(u.crew[1]) and 1 or 2
  if not crews.alive(u.crew[lead]) or flat(posOf(u.crew[lead]), posOf(ped)) > AWAY then
    for i = 1, #u.crew do if mine.knelt then crews.pose(u, i) end end
    mine.knelt, mine.down = nil, nil
    return "again"
  end
  mine.still = (n("ENTITY::GET_ENTITY_SPEED", ped) or 0) < 1.5
  if not mine.knelt then
    mine.knelt = now
    for i = 1, #u.crew do crews.face(u, i, ped) end
  elseif not mine.down and now - mine.knelt > 1200 then
    mine.down = true
    if n("PED::IS_PED_ON_FOOT", ped) then crews.pose(u, lead, "kneel") end
  end
  if not mine.still then return end
  mine.care = (mine.care or 0) + dt
  if mine.care > CARE_TIME * 0.7 and not mine.asked then
    mine.asked, mine.before, answered = true, health(), false
    vh.emit("ambulance", {})
  end
  if mine.care < CARE_TIME then return end
  healed(mine.before)
  return true
end
local function sendReal()
  if not cfg.real or not crews.can() then return end
  local mine = amb
  amb.gone = vh.ticks() + 240000
  amb.unit = crews.send{name = "Ambulance", cars = {{"ambulance", 0x7F996E99}, {"ambulance2", 0xFA358EC9}}, people = {"s_m_x_aa_emt_00", "s_f_x_aa_emt_00", "s_m_x_aa_medicalstaff_00"},
    count = 2, park = 13, colour = "green",
    goal = function() local p = me(); return p and posOf(p) end,
    place = function() local p = me(); if p then return posOf(p), p end end,
    work = care,
    fail = function(why, was)                     -- without a real one: they are with you a moment later, in the dark
      if amb ~= mine then return end
      local p = me() and posOf(me())
      mine.unit, mine.real, mine.knelt = nil, tostring(why), nil
      mine.start = vh.ticks()
      mine.at = math.max(mine.at, mine.start + 4000)
      mine.gone = mine.at + PATIENCE * 1000
      if p and was ~= "making" then mine.x, mine.y, mine.z = p.x, p.y, p.z end
      log("ambulance: no real one, " .. mine.real)
    end}
end
local function callAmbulance()
  local why = noAmbulance()
  if why then return say(why) end
  local p, s = posOf(me()), math.random(WAIT[1], WAIT[2])
  amb = {at = vh.ticks() + s * 1000, x = p.x, y = p.y, z = p.z}
  amb.start, amb.gone = vh.ticks(), amb.at + PATIENCE * 1000
  log("ambulance called, " .. s .. " s")
  sendReal()
  say("an ambulance is on its way. Stay where you are")
end
local function treat()                            -- the short way: dark for a moment
  local mine = amb
  mine.here = true
  vh.task_line("ambulance")
  vh.after(0, function()
    local function on(ms) vh.wait(ms); local p = me(); return amb == mine and p and not n("ENTITY::IS_ENTITY_DEAD", p) end
    if amb ~= mine then return end                 -- over in the moment before (a load, a death): nobody would lift the dark again
    vh.dim(0.85, 500, "The paramedics look after you ...")
    if not on(2000) then return amb == mine and endAmbulance() end
    local before = health()
    answered = false
    vh.emit("ambulance", {})
    if not on(1200) then return amb == mine and endAmbulance() end
    healed(before)
  end)
end
local function ambulanceText()                    -- what it does now, or nil
  local u = amb and amb.unit
  if not u then return amb and (vh.ticks() < amb.at and string.format("in %d s", math.ceil((amb.at - vh.ticks()) / 1000)) or "looks for you") or nil end
  if u.state == "driving" and u.far then return distText(u.far) end
  if u.state == "working" then return "looks after you" end
  return (u.state == "out" or u.state == "walking") and "The paramedics come to you" or "On its way"
end
vh.every(250, function()
  if not amb or amb.here then return end
  local now, ped = vh.ticks(), me()
  if not ped or n("ENTITY::IS_ENTITY_DEAD", ped) then return endAmbulance() end
  if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) or 0) > 0 then return endAmbulance("the ambulance turns back, the police are after you. Nothing to pay") end
  if mission() then return endAmbulance("the ambulance turns back. Nothing to pay") end
  local u = amb.unit
  if u then
    if now > amb.gone then return endAmbulance("the ambulance did not find you. Nothing to pay") end
    local working = u.state == "working"
    local move = working and amb.still == false or u.state == "driving" and (u.far or 999) < 120 and (n("ENTITY::GET_ENTITY_SPEED", ped) or 0) > 4
    return vh.task_line("ambulance", {left = "Ambulance", mid = move and "Stand still" or working and "The paramedics look after you" or ambulanceText(), right = "$" .. AMBULANCE,
      progress = working and clamp((amb.care or 0) / CARE_TIME, 0, 1) or nil, warn = move or nil})
  end
  if now < amb.at then
    return vh.task_line("ambulance", {left = "Ambulance", mid = string.format("%d s", math.ceil((amb.at - now) / 1000)), right = "$" .. AMBULANCE, progress = clamp((now - amb.start) / (amb.at - amb.start), 0, 1)})
  end
  if flat(posOf(ped), amb) <= NEAR_CALL and (n("ENTITY::GET_ENTITY_SPEED", ped) or 0) < 2 then return treat() end
  if now > amb.gone then return endAmbulance("the ambulance did not find you. Nothing to pay") end
  vh.task_line("ambulance", {left = "The ambulance is where you called", mid = "Go back and stand still", warn = true})
end)

-- Badly hurt: one key calls it.
local offer, offerTill, nextOffer, critical = nil, 0, 0, -99999
vh.on("critical", function() critical = vh.ticks() end)
local function closeOffer() if offer then vh.note_close(offer); offer = nil end end
vh.every(1000, function()
  local now = vh.ticks()
  if now - downAt < 3000 then return closeOffer() end
  if offer and (now > offerTill or amb or noAmbulance()) then closeOffer() end
  if offer or amb or not cfg.ask or now < nextOffer or not vh.has("prompt") then return end
  local h, max = health()
  if h <= 0 or not (h < max * 0.2 or now - critical < 3000) or noAmbulance() then return end
  nextOffer, offerTill = now + 60000, now + 15000
  offer = vh.prompt{text = "Call an ambulance", price = "$" .. AMBULANCE, on_use = function() closeOffer(); callAmbulance() end}
end)

-- ---------------------------------------------------------------------------------------------------- fire service
local seenPage = -99999                           -- somebody looks at the emergency page: is there a fire?
local cityBill                                    -- charge(), further down
local fire = load(vh.read_file("fire.lua"), "=fire")()(vh, {n = n, log = log, say = say, crews = crews, cfg = cfg, busy = busy, mission = mission, distText = distText,
  looking = function() return vh.ticks() - seenPage < 5000 end, S = S, runs = runs, charge = function(what, sum) return cityBill(what, sum) end, strict = strict})
local patrol = load(vh.read_file("patrol.lua"), "=patrol")()(vh, {n = n, log = log, say = say, crews = crews, cfg = cfg, mission = mission})
own = load(vh.read_file("ownarrest.lua"), "=ownarrest")()(vh, {n = n, log = log, crews = crews, patrol = patrol, distText = distText, S = S, runs = runs,
  wounded = load(vh.read_file("wounded.lua"), "=wounded")()(vh, {n = n, log = log, crews = crews, S = S, runs = runs, COP = patrol.COP, on = function() return cfg.wounded ~= false end})})      -- hurt: first aid before the cuffs
local helpers                                    -- = shared, below: carhelp.lua and bystander.lua
local function stopAll(why, back, loaded)
  own.stop(why, loaded)
  sos.stop()
  incident.stop(why)
  endTrip(back)
  endAmbulance()
  fire.stop()
  patrol.stop(why)
  closeOffer()
  report.stop()
  helpers.tow.stop(why, loaded)
  service.stop(why)
  counter.stop(why)
  helpers.carhelp.stop()
  helpers.bystander.stop()
  if loaded then helpers.bystander.forget() end
end
vh.on("player_died", function() stopAll("you are down", true) end)
vh.on("player_spawned", function() stopAll("the game was loaded", false, true) end)
local function ended(why)                         -- by its name, so that the test can run it
  local other = why == "load" or why == "undo" or why == "fresh"      -- another save: you are where it has you, and the fare is still in it
  report.halt(other); stopAll(other and "the game was loaded" or "City services was switched off", not other, other); helpers.tow.stop(why, other, true); S.clear("stopped"); crews.stop()
end
vh.on_stop(function(why) ended(why) end)

-- ---------------------------------------------------------------------------------------------------- offices and notices
local OFFICES = {                                 -- from and to: hours of the clock; words: its name on the map; app, path, link: the same on the phone
  {id = "hall", name = "Town hall", counter = true, from = 8, to = 17, words = {"City Hall", "Town Hall"}, about = "Your address, passes and permits, your shops and cars. Your own papers are in your Documents.", app = "phone.docs", link = "My documents", needs = "Phone apps"},
  {id = "mvo", name = "Motor vehicle office", from = 8, to = 16, about = "Licences, tests and registrations. All of it is done on the phone.", app = "economy.papers", link = "Licences and papers", needs = "Economy"},
  {id = "tax", name = "Tax office", counter = true, from = 9, to = 16, words = {"Tax Office"}, maybe = true, about = "Income tax, sales tax and road tax. On the phone, or at the counter with somebody who can help.", app = "economy.taxes", link = "My taxes", needs = "Economy"},
  {id = "police", name = "Police station", counter = true, words = {"Police", "Sheriff"}, about = "What the officers wrote down about you is in your police record.", app = "phone.docs", path = "d:police-supremacy|record", link = "My police record", needs = "Phone apps"},
  {id = "hospital", name = "Hospital", words = {"Medical Center", "Hospital", "Health"}, about = "Treatment is at the red markers of Injuries. Your report is on the phone.", app = "phone.docs", path = "d:injuries|report", link = "My medical report", needs = "Phone apps"},
  {id = "court", name = "Court office", counter = true, from = 9, to = 16, words = {"Courthouse"}, maybe = true, about = "What stands in your register, and small claims: wages, a deposit, a damaged car.", app = "phone.docs", path = "d:court|matter", link = "My court papers", needs = "Phone apps and Record and court"},
  {id = "post", name = "Post office", counter = true, from = 8, to = 18, words = {"Go Postal", "Post Office"}, maybe = true, about = "Registered letters are handed out here. The others come to your phone.", app = "phone.mail", link = "My mail", needs = "Phone apps"},
}
local holiday                                     -- {day, name}: City rhythm knows the days on which the offices stay shut
vh.on("city_day", function(_, v) if type(v) == "table" and tonumber(v.day) then holiday = type(v.holiday) == "string" and {day = v.day, name = v.holiday} or nil end end)
vh.after(2500, function() vh.emit("city_day_ask", {}) end)
local function hours(o)                           -- what it says now, and whether it is open
  if not o.from then return "open day and night", true end
  if holiday and holiday.day == S.day() and cfg.holidays then return string.format("closed today, %s. Opens tomorrow at %02d:00", holiday.name, o.from), false end
  local h = clock() // 60
  if h >= o.from and h < o.to then return string.format("open until %02d:00", o.to), true end
  return string.format("closed, opens at %02d:00", o.from), false
end
local WALLET, PAPERS = "licence.wallet", "economy.papers"
local function go(app, path, needs)
  if vh.has("phone_open") and (vh.phone_open(app, path or "") or app == WALLET and vh.phone_open(PAPERS, path == "" and "" or "licence:car")) then return end      -- the wallet can be switched off in its part
  say("this needs the part " .. needs)
end
local function licences(path)                     -- where licences are kept: the wallet of the part Licence and wallet while it is on, else Economy's papers. -> app, path, needs
  if runs("licence") then return WALLET, path, "Licence and wallet" end
  return PAPERS, path == "" and "" or "licence:car", "Economy"
end
vh.on("docs_ask", function()                      -- the day pass is a card in the wallet; an empty list takes it out again after midnight
  local list = pass == today() and {{id = "daypass", group = "Tickets", name = "Day pass", sub = "Bus and rail until midnight", tone = "good",
    items = {{kind = "card", text = "Day pass", sub = "Bus and rail", right = "valid", tone = "good", fields = {{"Runs out", "midnight"}}}}}} or {}
  town.docs(list)
  vh.emit("docs", {from = ID, list = list})
end)
local function charge(what, sum)                  -- a bill of the city: to Economy, else out of the wallet or the account (bills.lua)
  local how = bills.charge("City services", what, sum, {kind = "fine"})
  if how == "economy" then town.decided(what, sum) end      -- else it is written down when it is paid, with what was paid
  return how
end
cityBill = charge
local shared = {ID = ID, n = n, S = S, cfg = cfg, log = log, say = say, strict = strict, crews = crews, patrol = patrol, me = me, posOf = posOf, flat = flat, distText = distText, busy = busy, mission = mission, runs = runs,
  charge = charge, hospital = hospital, roadside = roadside, OFFICES = OFFICES, hours = hours, go = go, buyPass = buyPass, hasPass = hasPass,
  office = function(words) ask(); return nearest(offices, words) end,
  taken = function(kind) return kind == "ambulance" and amb ~= nil or kind == "patrol" and (patrol.busy() or own.on()) end}
shared.pass, shared.hook = passTime, load(vh.read_file("hook.lua"), "=hook")()(vh, shared)
shared.truck = load(vh.read_file("truck.lua"), "=truck")()(vh, shared)
service = load(vh.read_file("service.lua"), "=service")()(vh, shared)
shared.service = service
report = load(vh.read_file("report.lua"), "=report")()(vh, shared)
shared.report, shared.fire = report, fire
incident = load(vh.read_file("incident.lua"), "=incident")()(vh, shared)
shared.incident = incident
sos = load(vh.read_file("emergency.lua"), "=emergency")()(vh, shared)
shared.sos, helpers = sos, shared
shared.bill = function(what, sum) return bills.charge("City services", what, sum, {kind = "car"}) end
shared.billSay = function(...) return bills.say(...) end
shared.carhelp = load(vh.read_file("carhelp.lua"), "=carhelp")()(vh, shared)
shared.tow = load(vh.read_file("tow.lua"), "=tow")()(vh, shared)
shared.bystander = load(vh.read_file("bystander.lua"), "=bystander")()(vh, shared)
town = load(vh.read_file("town.lua"), "=townhall")()(vh, shared)
finePaid = function(b) town.decided(b.what, b.sum) end
shared.town, town.bought = town, receipts.bought
town.post.WORDS = {"Go Postal", "Post Office"}
for k, v in pairs(town.kinds) do back[k] = v end
counter = load(vh.read_file("counter.lua"), "=counter")()(vh, shared)
bus = load(vh.read_file("bus.lua"), "=bus")()(vh, shared)
local function notices()                          -- {text, sub, right, tone, app, path, needs}
  local out = {}
  local function put(text, sub, right, tone, app, path, needs) out[#out + 1] = {text = text, sub = sub, right = right, tone = tone, app = app, path = path, needs = needs} end
  if amb then put("Ambulance", "On its way to you", nil, "warn") end
  if fire.job() then put("Fire service", "On its way to the fire", nil, "warn", ID .. ".city", "emergency", "Phone apps") end
  if hasEconomy() then
    local owe, points = tonumber(economy.owe) or 0, tonumber(economy.points) or 0
    if owe > 0 then put(economy.late and "A bill is late" or "Open bills", economy.late and "It grows every day" or "Due within two days", string.format("$%d", owe), economy.late and "bad" or "warn", "economy.bank", "bills", "Economy") end
    if points > 0 then put("Licence points", "At twelve the licence is gone for a week", tostring(points), points >= 8 and "bad" or "warn", licences("points")) end
    if type(economy.papers) == "table" and economy.papers.suspended then put("Licence suspended", "You may not drive", nil, "bad", licences("points")) end
  end
  local body = lineOf("Body")
  for what, value in (body or ""):gmatch("(%a+) (%d+) %%") do
    local low = {food = "You are hungry", water = "You are thirsty", rest = "You need sleep"}
    if low[what] and tonumber(value) < 25 then put(low[what], nil, value .. " %", tonumber(value) < 10 and "bad" or "warn") end
  end
  local w = lineOf("Wounds")
  if w and w ~= "none" then put("You are hurt", w:sub(1, 60), nil, "bad", "phone.docs", "d:injuries|report", "Phone apps") end
  for _, l in ipairs(town.post.waiting()) do put("Registered letter", "From " .. l.sender .. ", at the post office", nil, "warn", ID .. ".city", "office:post", "Phone apps") end
  if #town.post.open() > 0 then put("Letters that want an answer", town.post.open()[1].subject, tostring(#town.post.open()), "warn", ID .. ".city", "office:post", "Phone apps") end
  if bus.running() then put("Bus", bus.text(), nil, "warn") end
  if counter.waiting() > 0 then put("Lost property", "Something has become of it", tostring(counter.waiting()), "good", ID .. ".city", "lost", "Phone apps") end
  if pass == today() then put("Day pass", "Bus and rail until midnight", "valid", "good") elseif hasPass() then put("Week pass", "Bus and rail", "valid", "good") end
  return out
end
local function weather()
  local rain = tonumber(n("MISC::GET_RAIN_LEVEL")) or 0
  return rain > 0.6 and "heavy rain" or rain > 0.15 and "rain" or "dry"
end

-- ---------------------------------------------------------------------------------------------------- the app
local function add(p, ...) for _, i in ipairs({...}) do p[#p + 1] = i end return p end
local function placeRow(s, d) return {text = "Lead me there", sub = s.name .. ", " .. distText(d), on = function() lead(s) end} end
local CALL_ASK = "Call an ambulance? The bill is $" .. AMBULANCE .. ". A health insurance pays its part."
local function emergency()
  seenPage = vh.ticks()
  if vh.ticks() - roadsideAt > 5000 then vh.emit("contacts_ask", {}) end
  local why, h, max = noAmbulance(), health()
  local car = shared.carhelp
  local p = {title = "Emergency", {kind = "card", text = "Who can come", fields = {{"Ambulance", amb and "coming" or "$" .. AMBULANCE}, {"Fire service", fire.job() and "coming" or "$0"}, {"Mechanic", car.word("mechanic")}, {"Tow truck", car.word("tow")}}}, {kind = "button", text = "Report an emergency", why = sos.why(), on = function() sos.start() end},
    {kind = "text", text = "For somebody else: an accident, a fire, somebody who lies there. The control room asks three things and sends who is needed."},
    incident.now() and {kind = "row", text = incident.KINDS[incident.now().kind], right = incident.line(), tone = incident.now().danger and "bad" or "warn"} or {kind = "text", text = "You are not billed for calling. Twice for nothing costs $150."},
    {kind = "head", text = "Your health", right = math.floor(h / max * 100 + 0.5) .. " %", tone = (hurt() or h < max * 0.4) and "bad" or h < max * 0.8 and "warn" or "good"},
    {kind = "button", text = "Call an ambulance", why = why, confirm = CALL_ASK, on = callAmbulance},
    amb and {kind = "row", text = "Ambulance", right = ambulanceText(), tone = "warn"} or {kind = "text", text = "Stay where you are, the paramedics come to you. You pay only when they have helped."},
    {kind = "section", text = "Fire service"},
    {kind = "button", text = "Call the fire service", why = fire.why(), confirm = "Call the fire service? It costs nothing.", on = fire.call}}
  add(p, {kind = "section", text = "Police"}, {text = "Report a crime", sub = report.case() and "Your report is being looked at" or "An officer comes to you", tone = report.case() and "warn" or nil, open = "report"})
  if fire.job() then add(p, {kind = "row", text = "Fire engine", right = fire.text(distText), tone = "warn"}) end
  if known() then
    local s, d = nearest(offices, OFFICES[5].words)
    if s then add(p, {kind = "section", text = "Nearest hospital"}, placeRow(s, d)) end
    s, d = nearest(offices, OFFICES[4].words)
    if s then add(p, {kind = "section", text = "Nearest police station"}, placeRow(s, d)) end
  end
  add(p, {kind = "section", text = "Your car"})
  for _, k in ipairs({{"mechanic", "Call a mechanic"}, {"tow", "Call a tow truck"}}) do
    add(p, {kind = "button", text = k[2], why = car.why(k[1]), confirm = k[2] .. " for " .. car.price(k[1]) .. "?", on = function() car.call(k[1]) end})
  end
  if cfg.towing ~= false then add(p, {text = "Tow service", sub = "To a garage, to your home, or for somebody else", right = shared.tow.on() and "coming" or nil, tone = shared.tow.on() and "warn" or nil, open = "tow"}) end
  if vh.ticks() - roadsideAt < 30000 then
    add(p, {text = "Roadside service", sub = "Fuel, engine and tyres", on = function() go("phone.contacts", "c:car-care|service", "Phone apps") end})
  end
  return p
end
local function towPage()                          -- tow.lua: what they can do for you here
  local p = {title = "Tow service", {kind = "text", text = "They load the car onto the truck and take it away. A garage mends it as well: that costs what a garage costs, and it is ready an hour and a half later."}}
  for _, l in ipairs(shared.tow.lines()) do
    local at = l.place
    add(p, {text = l.text, sub = l.sub, right = l.right, tone = "warn", on = function() lead(at) end})
  end
  add(p, {kind = "section", text = "Where to"})
  for _, o in ipairs(shared.tow.offers()) do
    add(p, {text = o.text, sub = o.sub, right = o.right, why = o.why, confirm = o.id ~= "other" and o.right and o.text .. " for " .. o.right .. "?" or nil, on = function() shared.tow.choose(o.id) end})
  end
  return add(p, {kind = "text", text = "A car insurance pays all but $50 of the tow. Somebody else's car costs you nothing: the control room only asks whether anybody is hurt."})
end
local function rail()
  ask()
  local p = {title = "Bus and rail"}
  local s, near, d = here()
  if not known() or not near then return add(p, {kind = "text", text = noPlaces()}) end
  local at = clock() + untilNext()
  local why = busy() or not n("PED::IS_PED_ON_FOOT", me()) and "Get out of the vehicle first" or amb and "The ambulance is on its way" or nil
  add(p, {kind = "head", text = s and s.name or "No station here", right = s and hhmm(at) or nil, sub = s and (untilNext() == 0 and "Leaves now" or "The next one, in " .. untilNext() .. " minutes") or "Stand within 120 m of one"},
    {text = "Day pass", sub = "All rides until midnight", right = hasPass() and "valid" or "$" .. DAY_PASS, tone = hasPass() and "good" or nil, why = hasPass() and "You have one" or busy(), confirm = "Buy a day pass for $" .. DAY_PASS .. "?", on = function() buyPass() end})
  if change > 0 then add(p, {text = "Travel card", sub = "Your change, for the next ride", right = "$0.50", tone = "quiet"}) end
  local list = {}
  local from = s or posOf(me())
  for _, t in ipairs(stations) do if t ~= s then list[#list + 1] = {t, flat(from, t)} end end
  table.sort(list, function(a, b) return a[2] < b[2] end)
  add(p, {kind = "section", text = s and "Where to" or "Stations near you"})
  for i, x in ipairs(list) do
    local t, far = x[1], x[2]
    local where = wayTo(from, t) .. ": " .. distText(far)       -- "label: value": each side has its own translation
    if s then
      local price = hasPass() and "day pass" or dollars(fare(far))
      add(p, {text = t.name, sub = where .. ", " .. minutesFor(far) .. " min", right = price, why = why, on = function() ride(t) end,
        confirm = string.format("%s: %s, leaves %s, arrives %s", t.name, price, hhmm(at), hhmm(at + minutesFor(far)))})
    elseif i <= 8 then add(p, {text = t.name, sub = where, right = "lead me", on = function() lead(t) end}) end
  end
  return p
end
local function office(o)
  local text, open = hours(o)
  local p = {title = o.name, {kind = "head", text = open and "Open now" or "Closed now", right = hhmm(clock()), sub = text, tone = open and "good" or "warn"}, {kind = "text", text = o.about}}
  if o.words then
    local s, d = nearest(offices, o.words)
    if known() and s then add(p, placeRow(s, d)) elseif known() and o.maybe then add(p, {kind = "text", tone = "quiet", text = "Their desk is in the town hall."}) else add(p, {kind = "text", tone = "quiet", text = known() and "No such place is known" or noPlaces()}) end
  end
  if o.counter then add(p, {kind = "text", tone = "quiet", text = "While it is open somebody stands outside it: take a number. A day pass costs $" .. counter.PASS .. " there."}); add(p, table.unpack(town.page(o))) end
  return add(p, {text = o.link, sub = o.from and "On the phone it never closes" or nil, on = function() if o.id == "mvo" then go(licences("")) else go(o.app, o.path, o.needs) end end})
end
local function view(path)
  if not me() then return {title = "City", {kind = "text", text = "Not now."}} end
  ask()
  if path == "emergency" then return emergency() end
  if path == "tow" then return towPage() end
  if path == "rail" then return rail() end
  if path:find("^report") then return report.page(path) end
  if path == "lost" then return counter.page() end
  if path == "meeting" then return town.meeting.page() end
  for _, o in ipairs(OFFICES) do if path == "office:" .. o.id then return office(o) end end
  if path == "offices" then
    local p = {title = "Offices"}
    for _, o in ipairs(OFFICES) do local text, open = hours(o); add(p, {text = o.name, sub = text, tone = open and "good" or "quiet", open = "office:" .. o.id}) end
    add(p, {text = "Town meeting", sub = town.meeting.text(), open = "meeting"})
    return add(p, {text = "Lost property", sub = "What you found and do not want to keep", right = counter.waiting() > 0 and tostring(counter.waiting()) or nil, open = "lost"})
  end
  if vh.ticks() - linesAsked > 3000 then linesAsked = vh.ticks(); vh.emit("day_ask", {peek = true}) end
  local s, near, d = here()
  local list = notices()
  if path == "notices" then
    local p = {title = "Notices", {kind = "head", text = "It is " .. hhmm(clock()), right = weather()}}
    for _, i in ipairs(list) do add(p, {text = i.text, sub = i.sub, right = i.right, tone = i.tone, on = i.app and function() go(i.app, i.path, i.needs) end or nil}) end
    if #list == 0 then add(p, {kind = "text", text = "Nothing to report. All is well."}) end
    return p
  end
  return {title = "City", {kind = "head", text = "City services", right = hhmm(clock()), sub = "Outside: " .. weather()},
    {text = "Emergency", sub = "Ambulance, fire service, police, your car", right = (amb or fire.job() or shared.carhelp.on()) and "coming" or nil, tone = (amb or fire.job() or shared.carhelp.on()) and "warn" or nil, open = "emergency"},
    {text = "Bus and rail", sub = known() and near and near.name .. ", " .. distText(d) or "Stations and departures", right = s and hhmm(clock() + untilNext()) or nil, open = "rail"},
    {text = "Offices", sub = "Opening hours and the way there", open = "offices"},
    {text = "Notices", sub = list[1] and list[1].text or "Nothing to report", right = #list > 0 and tostring(#list) or nil, tone = list[1] and list[1].tone or "quiet", open = "notices"}}
end
if vh.has("phone_app") then vh.phone_app{id = "city", name = "City", icon = "shield", colour = 0x2F7A7A, view = view} end
vh.on("contacts_ask", function()
  vh.emit("contacts", {from = ID, list = {{id = "ambulance", name = "Ambulance", sub = "The paramedics come to you", acts = {
    {act = "call", text = "I need help", right = "$" .. AMBULANCE, why = noAmbulance(), confirm = CALL_ASK}}},
    {id = "control", name = "Control room", sub = "When somebody else needs help", acts = {{act = "emergency", text = "There is an emergency", why = sos.why()}}},
    {id = "police", name = "Police", sub = "To report a crime", acts = {{act = "report", text = "I want to report a crime", why = report.why()}}},
    {id = "tow", name = "Tow service", sub = "For a car that does not go on", acts = {{act = "tow", text = "I need a tow truck", why = cfg.towing == false and "It is switched off" or busy()}}},
    {id = "fire", name = "Fire service", sub = "For a fire near you", acts = {{act = "fire", text = "It burns here", right = "$0", why = fire.why(), confirm = "Call the fire service? It costs nothing."}}}}})
end)
vh.on("contact_call", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  if v.act == "tow" and cfg.towing ~= false then shared.tow.dialog() elseif v.act == "call" then callAmbulance() elseif v.act == "fire" then fire.call() elseif v.act == "report" then if not (cfg.report and vh.has("phone_open") and vh.phone_open("city", "report")) then report.start() end elseif v.act == "emergency" then sos.start() end
end)

-- ---------------------------------------------------------------------------------------------------- the mod's page: the same without a phone
local function travel()
  ask()
  vh.after(1000, function()                       -- the answer of Map markers comes a moment later
    if not known() then return say(noPlaces()) end
    local s, near, d = here()
    if not s then
      if not near then return say("no station is known") end
      lead(near)
      return say("go to a station first: " .. near.name .. ", " .. distText(d))
    end
    local list = {}
    for _, t in ipairs(stations) do if t ~= s then list[#list + 1] = t end end
    table.sort(list, function(a, b) return flat(s, a) < flat(s, b) end)
    local options = {}
    for i = 1, math.min(6, #list) do local t, far = list[i], flat(s, list[i]); options[i] = {id = t.key, text = t.name .. " - " .. wayTo(s, t), right = minutesFor(far) .. " min, " .. (hasPass() and "day pass" or dollars(fare(far)))} end
    if #options == 0 then return say("no other station is known") end
    vh.decide{title = s.name, text = "The next one leaves at " .. hhmm(clock() + untilNext()) .. ".", options = options, confirm = "Get on", cancel = "Stay",
      on_answer = function(id) for _, t in ipairs(list) do if t.key == id then return ride(t) end end end}
  end)
end
local page = vh.page("City services")
page:section("Now")
page:status("Ambulance", function() return ambulanceText() or "not called" end)
page:status("Bills that wait (in testing)", function() return bills.word() end)      -- in testing: a payment the game refused is kept and tried again
page:status("Fire service", function() return fire.text(distText) or (fire.count or 0) > 0 and "not called, " .. fire.count .. " put out so far" or "not called" end)
page:status("False alarms (in testing)", function()      -- both were counted and kept since 1.0.0, and shown nowhere
  local f, e = tonumber(fire.alarms) or 0, sos.alarms()
  if f + e == 0 then return "none" end
  return "fire service " .. f .. ", emergency line " .. e .. ": the next one costs"
end)
page:status("Patrol car", function() return patrol.text(distText) end)
page:status("Your own arrest", function() return own.text() end)
page:help("In testing. Give yourself up to Police Supremacy and a patrol car takes you to the station: its page has the switch, Arrest as a scene.")
page:status("Vehicles with a crew", function() return service.text(distText) end)
page:help("A tow truck, a mechanic, a delivery or a debt collector, for the other mods that need one. One at a time.")
page:status("Tow service", function() return shared.tow.text() end)
page:help("In testing. A tow truck pulls the car onto its bed and drives off with it. When that does not work, the car is fetched later, when nobody looks.")
page:status("Several services at one place", function() return incident.text() end)
page:help("In testing. After an accident, a fire or an attack police, fire service and medics come to one place and work in order: what is dangerous first, then the fire, then the hurt.")
page:status("Your reports", function() return report.text() end)
page:status("Counter", function() return counter.text() end)
page:status("Post office", function() local w, o = #town.post.waiting(), #town.post.open() return w > 0 and w .. " to fetch" or o > 0 and o .. " to answer" or "nothing for you" end)
page:status("Town meeting", function() return town.meeting.text() end)
page:status("Bus", function() return bus.text() or "none is coming" end)
page:status("Next departure", function() return hhmm(clock() + untilNext()) end)
page:status("Day pass", function() return pass == today() and "until midnight" or hasPass() and "a week pass" or "none" end)
page:status("Rides so far", function() return rides end)
page:section("Services")
page:action("Report an emergency", function() sos.start() end)
page:help("For somebody else. The control room asks what happened, how many are hurt and whether it is dangerous: who comes, and in which order, follows from what you say. A second false alarm costs money.")
page:action("Call an ambulance ($" .. AMBULANCE .. ")", callAmbulance)
page:help("A real ambulance drives to you and two paramedics look after you (needs SETTINGS > Labs > experimental spawning). When it cannot come, the picture goes dark for a moment instead. With Injuries it stops every bleeding and brings your health to 60 %, without it your health is filled. With Economy it is a bill, and a health insurance pays its part.")
page:action("Tow service", function() if cfg.towing == false then return say("this is switched off below") end shared.tow.dialog() end)
page:help("In testing. Your car goes to the nearest garage or to your home, or is only made to run again. A broken car of somebody else is taken off the road and costs you nothing.")
page:action("Call the fire service", fire.call)
page:help("Within 65 m of a fire. A fire engine comes, puts it out and costs nothing. Its crew may ask you what you saw. A false alarm is written down the second time.")
page:action("Report a crime", report.start)
page:help("A patrol car comes, the officer asks once more, and the result is in your mail the next day of the game. Only what really happened near you in the last two minutes counts: a false report costs $150, unless you take it back.")
page:action("Answer a letter", town.post.ask)
page:help("Letters that want an answer, also without Phone apps. A registered one lies at the post office: outside it somebody hands it to you, or it is read out in the City app for $9.")
page:action("Speak at the town meeting", town.meeting.go)
page:help("Every ten days the town decides one thing, and it holds until the next time. On the day, between 17 and 21, at the town hall. A letter comes two days before; a vote in writing counts less.")
page:action("Take the bus or train", travel)
page:help("Within 120 m of a station: the six nearest others. Elsewhere it leads you to the nearest station. All of them are in the City app on the phone. Needs the part Map markers.")
page:action("Buy a day pass ($" .. DAY_PASS .. ")", function() buyPass() end)
page:help("Every ride until midnight.")
if page.settings then
  local set = page:settings({
    {id = "real", label = "A real ambulance comes", section = "Settings", default = true, help = "Off: the picture goes dark for a moment instead, as it was before. Needs experimental spawning."},
    {id = "ask", label = "Offer an ambulance when badly hurt", default = true, help = "Below a fifth of your health, or when you lose consciousness: one key calls it."},
    {id = "fire", label = "The fire service comes by itself", default = true, help = "When something burns near you for some seconds. Off: only when you call it."},
    {id = "patrol", label = "A patrol car for the arrested", default = true, help = "In testing. Somebody whom Police Supremacy, Street life, City traffic, Police duty or Partner had arrested is fetched and driven off. Off, or without experimental spawning: they are led away on foot."},
    {id = "towing", label = "Tow trucks take cars away", default = true, help = "In testing. The car stands on the bed of the truck and goes with them. Off: a tow truck only comes, and makes your car run again."},
    {id = "roadclear", label = "The police have the road cleared", default = true, help = "In testing. Broken cars that block the road after an accident are towed: two by truck, the others when nobody looks. Your own is never touched."},
    {id = "impound", label = "Your car is towed when you are arrested", default = false, help = "In testing. When it stands in the road, it is locked at the police station until you pay $180. Off: it stays where it is."},
    {id = "wounded", label = "First aid when you are arrested hurt", default = true, help = "In testing. The officers lay you down, hold the bleeding if they can, and an ambulance comes before the cuffs. Off: you are cuffed at once."},
    {id = "crews", label = "Vehicles for the other mods", default = true, help = "In testing. A tow truck, a mechanic, a delivery or a debt collector drives up when another mod asks for one, and one person gets out. Off, or without experimental spawning: that mod does it without."},
    {id = "incident", label = "Several services at one place", default = true, help = "In testing. Accidents, fires and attacks bring police, fire service and medics who wait for each other. Off: each of them comes for itself, as before. Needs experimental spawning."},
    {id = "helpcall", label = "Offer to call for help", default = true, help = "In testing. Beside somebody who is badly hurt one key calls the control room. Not while you are on duty yourself."},
    {id = "bystander", label = "Passers-by call for help", default = true, help = "In testing. Somebody is badly hurt, or something burns, and nobody reports it: after some seconds a passer-by who sees it takes out the phone. At most every four minutes, and not for what you did yourself."},
    {id = "bus", label = "A real bus takes you", default = true, help = "In testing. It drives up to the station, you get on, and one key skips the rest of the way. When none comes, the picture goes dark for a moment instead, as before."},
    {id = "counter", label = "Somebody at the counters", default = true, help = "In testing. While the town hall, the tax office, the court office, the post office or a police station is open, somebody stands outside it: take a number and wait until it is called. Things you found are handed in there, and the clerk goes through your matters with you."},
    {id = "post", label = "Letters go through the post office", default = true, help = "In testing. Registered letters lie there for you, and a letter with a day to answer by stands in the planner. Off: every letter comes straight to your phone."},
    {id = "meeting", label = "Town meeting", default = true, help = "In testing. Every ten days a vote on one thing: fares, stalls, closing time, cars, rents. The parts that can hear it obey. Off: none is called and nothing holds."},
    {id = "holidays", label = "Offices close on holidays", default = true, help = "In testing. City rhythm knows the days. The phone never closes, and neither do the police and the hospital."},
    {id = "account", label = "Bills may be paid from the account", default = false, help = "In testing. On: a bill your wallet does not hold is booked from your account. Off: you pay what the wallet has and the rest is written off, as it was. With Economy on the bill goes there either way."},
    {id = "alarmbill", label = "A false alarm of the fire service costs money", default = true, help = "In testing. Without Police Supremacy the city bills the second false alarm with $150, as the control room does for its own. Off: it is only written down."},
    {id = "report", label = "Reporting a crime", default = true, help = "On the phone, on this page and at the counter of a police station. For this the mod looks round you every few seconds for fights, shots and fires."},
    {id = "vouch", label = "The police station gives its word for you", default = true, help = "In testing. After two reports of the last 30 days that led to an arrest, and none made up, the station vouches for you: for permits, the court and the register."},
    {id = "inside", label = "Reports inside the station", default = true, help = "In testing. At the counter of the police station of Hamlet you are taken in, and an officer at the desk writes down what you saw. Does the game not let you in, a patrol car comes as everywhere."},
  })
  setmetatable(cfg, {__index = set})
  for k in pairs(cfg) do cfg[k] = nil end         -- from now on the page's values
end
page:section("Try it")
page:action("Test: a small fire and the fire service", fire.test)
page:help("Lights a small fire 14 m in front of you and sends a fire engine. Stand in a street, away from other cars.")
page:action("Test: a vehicle with a crew comes", function() service.test() end)
page:help("One after the other with each press: tow truck, mechanic, delivery, debt collector, patrol car, ambulance. They come to where you stand, do their work for a moment and drive off.")
page:action("Test: a patrol car fetches somebody", patrol.test)
page:help("Somebody with their hands up stands in front of you, and a patrol car comes for them. Stand in a street. Nobody is hurt and it costs nothing.")
vh.every(4000, function()
  if not me() or vh.has("paused") and vh.paused() then return end
  town.post.tick()
  town.meeting.tick()
  if cfg.meeting == false and town.meeting.text ~= nil and vh.store.get("meeting", {}).topic then town.meeting.off() end
end)
vh.on("save_loaded", function() town.reload() sos.reload() end)
vh.on("player_spawned", function() holiday = nil; town.reload(); sos.reload(); vh.after(2500, function() vh.emit("city_day_ask", {}) end) end)
