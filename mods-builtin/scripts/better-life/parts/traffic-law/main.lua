-- Traffic rules. Part of Better Life (VINCO, PolyForm Noncommercial 1.0.0).
-- A speed limit for the road you are on, and the offences the game itself keeps count of: against the traffic, a red
-- light, the pavement, hitting another car. Only what an officer sees counts. With Police Supremacy running this part
-- only measures and tells it (event "traffic_offence" {what}; "road_limit" {limit, road} in m/s goes out always, once a second): its officers pull you
-- over. Without it this part writes the ticket itself: a bill to the Economy part with points on the licence, else
-- vh.cash_take, and a star when you can't pay or it is the third time.
--   the limit      the road's own: _UNNAMED::_0x0E2EAF351DD42328 (vehicle, mph) returns the limit of the road link the
--                  driver is on, in m/s, and -1.0 when there is none. Checked in the program of build 1.0.2.1: the
--                  function reads a half float of the link, has -1.0 as its "none" and multiplies by 2.237 (m/s to
--                  mph) when the second argument is set; the game's scripts compare GET_ENTITY_SPEED with it. Its
--                  name is _GET_SEGMENT_SPEED_LIMIT_FOR_VEHICLE. Where a road has none the fixed limit counts
--   the counters   six functions that give the milliseconds since something last happened, all out of one block of
--                  the player's record (checked in the program: +0x3658, +0x3678, +0x3918, +0x3938, +0x3958, +0x3978).
--                  Which is which was read from the program; the driving test in the game on 2026-12-22 bears it
--                  out: "hit a vehicle" fired with City traffic's own "you hit a car", "hit a person" two seconds after
--                  "on the pavement" and with the star for it. Each offence has its own switch all the same:
--                    PLAYER::_0x7BEA0023BBB4007C  drove against the traffic     PLAYER::_0x1AD78A0216DC5A93  ran a red light
--                    PLAYER::_0x67F00F0822E9711A  drove on the pavement         PLAYER::_0x344BA8917949F47F  hit a vehicle
--                    PLAYER::_0xA165B007F6008060  hit a person                  PLAYER::_0x2914A92283CD0C67  near miss
--                  "Against the traffic" also reads "just now" for somebody who drives as they should: it only counts when our own look
--                  at the lane and the side of the road says the same (lane.lua, also in Licence and Economy)
--   alcohol        PED::_GET_PED_DRUNKNESS, 0 to 1: from 0.4 the game calls you drunk
--   cameras        30 fixed ones and three that move each day (cameras.lua, cameras.txt). The letter comes an hour or two of the game later
--   points         seven clean days of the game take three off, the course four (event "points_gone")
--   the mark       how you drive, 0 to 100 (style.lua), and the course with three exercises
--   lights         no function of the game says whether your lights or an indicator are on. Turning without one is only judged when another
--                  mod tells it with the event "indicators" {side = "left", "right" or nothing}; driving without lights is not judged at all
--   the record     every ticket and letter goes out as "offence"; the part Traffic stop is asked first when it is there ("stop_ask")
--   the ticket     tickets.lua keeps it: the fine is paid at once, the points wait until it is over, and it can be objected to
--   per person     points, mark, letters and tickets are kept for Jason and for Lucia
--   an officer     a person whose model name says police (police.lua), within 50 m, with a clear line of sight; 80 m when you are too
--                  fast: they measure you, and the officer at your window says the number
-- Hardcore has speeding fines of its own: switch them off there when you use this part.

local page = vh.page("Traffic rules")
local function n(name, ...) return vh.native(name, ...) end
local ROAD = "_UNNAMED::_0x0E2EAF351DD42328"
-- key, counter, label, how long it must go on (ms; 0 = once is enough), on at first
local COUNTERS = {
  {"wrongway", "PLAYER::_0x7BEA0023BBB4007C", "Against the traffic", 3000, true},
  {"redlight", "PLAYER::_0x1AD78A0216DC5A93", "A red light", 0, true},
  {"pavement", "PLAYER::_0x67F00F0822E9711A", "On the pavement", 2000, true},
  {"hitcar", "PLAYER::_0x344BA8917949F47F", "Hitting a vehicle", 0, true},
  {"hitped", "PLAYER::_0xA165B007F6008060", "Hitting a person", 0, true},
  {"nearmiss", "PLAYER::_0x2914A92283CD0C67", "Near miss (only counted)", 0, false},
}
local FINE = {turn = 50, speed = 150, fast = 400, wrongway = 200, redlight = 250, pavement = 150, hitcar = 250, hitped = 500, drunk = 600}
local POINTS = {turn = 0, speed = 3, fast = 4, wrongway = 2, redlight = 3, pavement = 2, hitcar = 3, hitped = 6, drunk = 6}
local WORD = {turn = "turning without an indicator", speed = "speeding", fast = "speeding by far", wrongway = "driving against the traffic", redlight = "running a red light",
              pavement = "driving on the pavement", hitcar = "hitting another vehicle", hitped = "hitting a person", drunk = "driving drunk"}
local ID = "traffic-law"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local PLACES = {{"Top right", 0.93, 0.20}, {"Bottom right", 0.93, 0.62}, {"Bottom left", 0.07, 0.62}, {"Top left", 0.07, 0.20}}
local FIXED = {13.4, 17.9, 22.4, 25.0, 29.1, 33.5, 40.2}

local cfg = vh.store.get("cfg", {})
local function def(k, v) if cfg[k] == nil then cfg[k] = v end end
def("source", 1); def("fixed", 25.0); def("slack", 10); def("sign", true); def("place", 2); def("measure", true); def("on_drunk", true)
for _, c in ipairs(COUNTERS) do def("on_" .. c[1], c[5]) end
def("cameras", true); def("flash", true); def("camera_map", false); def("on_turn", false); def("on_papers", true); def("object", true)
local function save() vh.store.set("cfg", cfg) end
local function me() local p = n("PLAYER::PLAYER_PED_ID"); return p and p ~= 0 and p or nil end
local function imperial() return vh.has("units") and vh.units() == "imperial" end
local function shown(ms) return math.floor(ms * (imperial() and 2.23694 or 3.6) + 0.5) end
local function unit() return imperial() and "mph" or "kph" end

local limit, road, speed, driving = nil, nil, 0, false
local overSince, lastTicket, tickets, recent = nil, -99999, 0, {}
local since, counts, last = {}, {}, {}             -- per counter: going on since, how often this session, the last reading
local economyAt, economyPoints, economyPapers = -99999, nil, nil
vh.on("economy", function(_, v)
  economyAt = vh.ticks()
  if type(v) == "table" then economyPoints, economyPapers = tonumber(v.points), type(v.papers) == "table" and v.papers or nil end
end)
local licence, licenceAt = nil, -99999            -- from the part Licence and wallet
vh.on("licence", function(_, v) if type(v) == "table" and type(v.kinds) == "table" then licence, licenceAt = v, vh.ticks() end end)
local function hasLicence() return vh.ticks() - licenceAt < 25000 end
local function hasEconomy() return vh.ticks() - economyAt < 10000 end
local function supreme() return vh.better and vh.better.running("police-supremacy") or false end
local function inMission() return vh.has("mission") and vh.mission() == true end
local isPolice
do                                                 -- without its second file the part runs all the same
  local text, why = vh.read_file("police.lua")
  local ok, asks = pcall(function() return (load(text, "=police")()(vh)) end)
  if ok then isPolice = asks else
    vh.log("traffic-law: nobody counts as police until the next start, police.lua " .. (why or text and "is damaged" or "is not there"))
    isPolice = function() return false end
  end
end
local function copSees(ped, far)                  -- far: too fast is measured, not only seen, so it reaches further
  for _, p in ipairs(vh.nearby_people(far and 80 or 50, far and 32 or 24)) do
    if isPolice(p) and n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", p, ped, true, false) then return true end
  end
  return false
end
local function read(name, ...)
  local ok, v = pcall(n, name, ...)
  return ok and type(v) == "number" and v or nil
end

-- What counts for longer: the points of this part while nobody else keeps them, the last offence, the course the court ordered.
local my, whose = {points = 0}, nil
local function saveMy() if whose then vh.store.set("points_" .. whose, my) end end
local function points() return hasLicence() and tonumber(licence.points) or hasEconomy() and economyPoints or my.points end
local function addPoints(count, why)
  my.points = math.min(99, my.points + count)
  saveMy()
  vh.emit("points", {points = count})
  vh.emit("licence_set", {points = count, why = why})
end
local function lessPoints(count)              -- licence_set only ever adds: taking away has its own event
  my.points = math.max(0, my.points - count)
  saveMy()
  vh.emit("points_gone", {points = count})
end
local file = load(vh.read_file("tickets.lua"), "=tickets")()(vh, ID, S, {on = function() return cfg.object end, points = addPoints, gone = lessPoints})
local offences = 0
local function offend(what, fine, o)              -- for the record, and the court. o.due: what of the fine is still open, o.paid: what was paid at once
  offences = offences + 1
  local id = ID .. ":" .. S.minute() .. ":" .. offences
  if inMission() then return id end
  my.last = S.day()                               -- the clean days begin anew
  saveMy()
  local heavy = what == "fast" or what == "hitcar" or what == "hitped" or what == "drunk"
  local text = (o.words or WORD[what]) .. (o.camera and ", a camera" or "")
  vh.emit("offence", {id = id, from = ID, key = what, what = text, grade = heavy and not o.camera and 2 or 1, seen = o.camera and "camera" or "officer", evidence = o.camera and 60 or 70, fine = fine,
                      due = o.due, paid = o.paid, area = o.area or S.area(), day = S.day(), photo = o.photo})
  S.deed("traffic", {seen = o.camera and "camera" or "officer", area = o.area})
  return id
end
local function spent(sum, what) vh.emit("expense", {from = ID, what = what, sum = sum, kind = "law", t = S.minute()}) end
local function bill(from, sum, what, id) vh.emit("bill", {from = from, what = what, amount = sum, kind = "fine", offence = id, t = S.minute()}) end
local function night() local h = S.hour(); return h >= 21 or h < 6 end
local checked                                     -- the day the papers of a car were last looked up by its plate

local function ticket(ped, what, now)
  lastTicket = now
  local fresh = {}
  for _, t in ipairs(recent) do if now - t < 600000 then fresh[#fresh + 1] = t end end
  fresh[#fresh + 1] = now
  recent = fresh
  tickets = tickets + 1
  local amount = FINE[what] * (#recent >= 2 and 2 or 1)
  local text = WORD[what]
  -- A forged card looks valid where there is none, but not when the licence is suspended, has run out or the card is lost.
  local forged = hasLicence() and licence.kinds.car == "none" and licence.card ~= "lost" and type(licence.forged) == "table" and licence.forged.car == true
  local none = hasLicence() and licence.kinds.car ~= "valid" and not forged
  if none then amount = amount + 300 end
  if none then text = text .. ", no valid licence" end
  local extra = {}
  if cfg.on_papers and economyPapers and hasEconomy() and checked ~= S.day() and (economyPapers.kind or "car") == "car" then      -- the plate says it
    if economyPapers.registered == false then amount, extra[1] = amount + 100, "car not registered" end
    if economyPapers.insured == false then amount, extra[#extra + 1] = amount + 150, "no insurance" end
  end
  if #extra > 0 then text = text .. ", " .. table.concat(extra, ", ") end
  amount = S.cost(amount)
  if what == "speed" or what == "fast" then text = string.format("%s, %d %s where %d is the limit", text, shown(speed), unit(), limit and shown(limit) or 0) end
  vh.log(string.format("traffic-law: an officer saw %s (%.1f m/s, limit %s), ticket %d in ten minutes", WORD[what], speed, limit and string.format("%.1f", limit) or "none", #recent))
  if #recent >= 3 then
    offend(what, 0, {words = text, due = 0})
    n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", ped, 1)
    return vh.notify("Police: " .. text .. ", for the third time. They want a word")
  end
  if #extra > 0 then checked = S.day() end
  local eco = hasEconomy()
  local took = not eco and vh.cash_take(amount, "A ticket") == true
  local id = offend(what, amount, {words = none and WORD[what] .. ", no valid licence" or nil, due = took and 0 or amount})
  local place, fast = file.place(S.pos(ped)), what == "speed" or what == "fast"
  local paid = false
  if eco then
    bill("Police", amount, WORD[what], id)
    paid = true
    vh.notify(string.format("Ticket: %s. $%d, on your bills", text, amount))
  elseif took then
    paid = true
    spent(amount, "a ticket, " .. WORD[what])
    vh.emit("record_set", {id = id, state = "paid"})      -- paid is settled, a heavy one as well
    vh.notify(string.format("Ticket: %s. $%d", text, amount))
  end
  file.add{id = id, key = what, what = WORD[what], fine = paid and amount or 0, billed = eco or nil, points = POINTS[what], grade = 1, place = place, speed = fast and speed or nil, limit = fast and limit or nil, officer = "a patrol", dark = night()}
  if not paid then
    n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", ped, 1)
    vh.notify("Police: " .. text .. ", and you can't pay the ticket")
  end
end

-- The part Traffic stop comes to the window when it is there. It has a second to answer; if it does not, the ticket is written as before.
local asked, stopKnown = nil, false               -- asked: {id, what, till, theirs, since}
local function stopPart() return stopKnown or vh.better ~= nil and vh.better.running("traffic-stop") == true end
local function seen(ped, what, now)
  if not stopPart() then return ticket(ped, what, now) end
  offences = offences + 1
  asked = {id = ID .. ":" .. now .. ":" .. offences, what = what, till = now + 1000, since = now}
  vh.emit("stop_ask", {id = asked.id, from = ID, what = WORD[what], key = what, fine = FINE[what], speed = speed, limit = limit, place = file.place(S.pos(ped)), grade = (what == "speed" or what == "redlight" or what == "wrongway" or what == "pavement") and 1 or 2})
end
vh.on("stop_state", function(_, v)
  local a = asked
  if not a or type(v) ~= "table" or v.id ~= a.id then return end
  if v.state == "none" then a.till = 0 return end
  a.theirs, a.since, stopKnown, lastTicket = true, vh.ticks(), true, vh.ticks()
  if v.state ~= "over" then return end
  asked = nil
  vh.log("traffic-law: Traffic stop is over: " .. tostring(v.result))
  if v.result == "ticket" or v.result == "arrest" or v.result == "fled" then tickets = tickets + 1; my.last = S.day(); saveMy() end
  if v.result == "fled" then
    vh.after(1500, function() local ped = me(); if ped and not inMission() and (n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) or 0) == 0 then n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", ped, 1) end end)
  end
end)
local function tickAsked(now)
  local a = asked
  if not a then return end
  if a.theirs then if now - a.since > 180000 then asked = nil end return end
  if now < a.till then return end
  asked = nil
  local ped = me()
  if ped and driving and not inMission() then ticket(ped, a.what, now) end      -- a mission began meanwhile: nothing comes of it
end

-- ---------------------------------------------------------------------------------------------------- cameras, the mark, the course
local style, cameras
local COURSE = 300
local H = {n = n, cfg = cfg, shown = shown, unit = unit, word = WORD}
-- passed: true, false or nil (broken off). Broken off by something you did not choose (why "kept": a mission, your death, the part
-- switched off) the fee stays paid for the next try (my.paid, written when it was paid: a save made in the course knows it, too).
function H.courseOver(passed, c, why)
  if c.test then return vh.notify("Driving course: " .. (passed and "passed. It was only a trial" or passed == false and "failed: " .. tostring(why) or "broken off")) end
  if passed == nil and why == "kept" then
    if my.paid then return vh.note{kind = "info", title = "Driving course", text = "Broken off. Your fee counts for the next try"} end
    return vh.notify("Driving course: broken off")
  end
  if my.paid then my.paid = nil; saveMy() end
  if passed then
    lessPoints(4)
    style.my.score = math.min(100, style.my.score + 10)
    style.save()
    my.course = nil
    saveMy()
    vh.emit("course_done", {from = ID, points = 4})
    vh.note{title = "Driving course", text = "Passed. Four points less on your licence"}
  else vh.note{kind = "alarm", title = "Driving course", text = passed == false and "Not passed: " .. tostring(why) .. ". You can try it again" or "Broken off. The fee is gone"} end
end
style = load(vh.read_file("style.lua"), "=style")()(vh, H, S)
cameras = load(vh.read_file("cameras.lua"), "=cameras")()(vh, H, S)
local function startCourse(test)
  if style.course() then return vh.notify("Driving course: it is running") end
  if not driving then return vh.notify("Driving course: sit at the wheel of a car first") end
  if not S.free() then return vh.notify("Driving course: not now") end
  if not test then
    local price = (my.course or my.paid) and 0 or S.cost(COURSE)      -- the one of the court is paid with the verdict; one that was broken off is paid already
    if price > 0 and not vh.cash_take(price, "A driving course") then return vh.notify("Driving course: you do not have $" .. price) end
    if price > 0 then spent(price, "a driving course"); my.paid = true; saveMy() end
  end
  style.start(test)
end
local function letter(m)                          -- the fine for a flash: now it costs money
  local allowed = m.limit and shown(m.limit) or 0
  local text = string.format("On the way %s you drove %d %s where %d is the limit.", tostring(m.name), shown(tonumber(m.speed) or 0), unit(), allowed)
  local word = WORD[m.what] or "speeding"
  local fine, how = S.cost(math.floor((tonumber(m.fine) or 150) * style.factor())), nil
  local paid, eco = fine, hasEconomy()
  if eco then how = "The fine of $" .. fine .. " is on your bills."
  elseif (vh.bank() or 0) >= fine and vh.bank_take(fine, "A fine by letter") then spent(fine, "a letter, " .. word); how = "The fine of $" .. fine .. " was taken from your account."
  elseif (vh.cash() or 0) >= fine and vh.cash_take(fine, "A fine by letter") then spent(fine, "a letter, " .. word); how = "The fine of $" .. fine .. " is paid."
  else paid = 0; how = "You have no money for the fine of $" .. fine .. ". This time it stays at the points." end
  local id = offend(WORD[m.what] and m.what or "speed", fine, {camera = true, photo = m.photo, area = m.area, due = eco and fine or 0, paid = eco and 0 or paid})
  if eco then bill("Traffic office", fine, word, id) end
  local t = file.add{id = id, key = WORD[m.what] and m.what or "speed", what = word, fine = paid, billed = eco or nil, points = POINTS[m.what] or 3, grade = 1, place = "on the way " .. tostring(m.name), speed = m.speed, limit = m.limit, camera = true, photo = m.photo}
  if t then how = how .. " You can object in Documents until tomorrow night." end
  vh.emit("mail", {from = ID, sender = "Traffic office", subject = "Speed camera", text = text .. " " .. how .. (m.photo and " The photo shows your face." or "")})
  vh.notify("Traffic office: a letter about a speed camera, $" .. fine)
end
local indicator, indicatorAt, turnFrom, blinker = nil, -1e9, nil, nil      -- which one blinks, told by another mod; the turn that goes on
vh.on("indicators", function(_, v) 
  if type(v) ~= "table" then return end
  indicator, blinker = v.side, v.from
  indicatorAt = v.off and -1e9 or vh.ticks()      -- off: its switch is off, so nothing blinks any more, and nothing is held against you
end)
local function blinks(now)                        -- can we hear of an indicator at all? Only while whoever tells it runs
  return now - indicatorAt < 600000 or indicatorAt > 0 and blinker == "car-care" and vh.better ~= nil and vh.better.running ~= nil and vh.better.running("car-care") == true
end
local function tickTurn(now, car)                 -- 60 degrees within five seconds, and nothing blinked
  if not cfg.on_turn or not blinks(now) then turnFrom = nil; return nil end
  local h = math.deg(n("ENTITY::GET_ENTITY_HEADING", car) or 0)
  if speed < 3 or speed > 18 then turnFrom = nil; return nil end
  if indicator then turnFrom = {h = h, at = now, lit = true} return nil end
  if not turnFrom or now - turnFrom.at > 5000 then turnFrom = {h = h, at = now} return nil end
  if turnFrom.lit then if now - turnFrom.at > 3000 then turnFrom = nil end return nil end
  if math.abs((h - turnFrom.h + 180) % 360 - 180) > 60 then turnFrom = nil; style.down("turn"); return "turn" end
end
vh.on("verdict", function(_, v)                   -- the court ordered the course
  if type(v) ~= "table" or v.result ~= "course" then return end
  my.course = {id = v.id, till = S.day() + math.max(1, tonumber(v.days) or 5)}
  saveMy()
  vh.notify("Traffic rules: the court wants you to take the driving course. It costs you nothing")
end)
vh.on("course_done", function(_, v)               -- the course of the driving school counts for the court as well
  if type(v) == "table" and v.from ~= ID and my.course and (v.id == nil or v.id == "drive") then my.course = nil; saveMy() end
end)
local dayDone
local function turn()                             -- somebody else is played now: their points, their mark
  local now = file.who()
  if not now or now == whose then return end
  if whose then my.on = S.day(); saveMy(); style.save() end      -- from today on their days wait
  whose, dayDone, checked = now, nil, nil
  local function kept(name)                       -- before 0.6 both shared one: it goes to the one who is played first
    local v = vh.store.get(name .. "_" .. now, nil)
    if type(v) == "table" then return v end
    local old = vh.store.get(name, nil)
    if type(old) ~= "table" or old.moved then return {} end
    v = {}
    for k, x in pairs(old) do v[k] = x end
    old.moved = now
    vh.store.set(name, old)
    return v
  end
  local v = kept("points")
  my.points, my.last, my.course, my.paid = math.max(0, math.min(99, tonumber(v.points) or 0)), tonumber(v.last), type(v.course) == "table" and v.course or nil, v.paid == true or nil
  -- So many days nobody played this one: the day by which the court wants the course waited as long, and so did the clean days.
  local today = S.day()
  local away = tonumber(v.on) and today - v.on or 0
  if away > 0 and away < 2000 then
    if my.course and tonumber(my.course.till) then my.course.till = my.course.till + away end
    if my.last then my.last = my.last + away end
  end
  my.on = today
  saveMy()
  style.turn(now, kept("style"))
end
local function newDay()                           -- once a day of the game
  local today = S.day()
  if dayDone == today then return end
  dayDone = today
  if my.on ~= today then my.on = today; saveMy() end
  if my.last and my.last > today then my.last = today end      -- an older save was loaded
  my.last = my.last or today
  if today - my.last >= 7 then
    my.last = today
    saveMy()
    if hasLicence() then my.points = math.max(0, my.points - 3); saveMy()      -- the part Licence takes its own off by itself
    elseif points() > 0 then
      lessPoints(3)
      vh.notify("Traffic rules: seven days without an offence. Three points less")
    end
  end
  if my.course and today > (tonumber(my.course.till) or 0) then
    my.course = nil
    saveMy()
    local fine, how = S.cost(400), nil
    if hasEconomy() then bill("Court", fine, "course not taken"); how = "$" .. fine .. " more on your bills"
    elseif (vh.bank() or 0) >= fine and vh.bank_take(fine, "A course not taken") or (vh.cash() or 0) >= fine and vh.cash_take(fine, "A course not taken") then spent(fine, "a course not taken"); how = "$" .. fine .. " are gone for it"
    else addPoints(2, "a course not taken"); how = "You have no money for the fine, so it is two points" end
    vh.notify("Traffic rules: you did not take the course in time. " .. how)
  end
  cameras.today(today)
  if cfg.cameras and #cameras.list > cameras.count() then
    local c = cameras.list[cameras.count() + 1]
    S.news("Speed checks today, one of them " .. c.name, {kind = "traffic", area = S.area(c)})
  end
end
vh.every(1000, function()
  if vh.paused() or not me() then return end
  turn()
  if inMission() then return end
  newDay()
  for _, m in ipairs(cameras.due(whose)) do letter(m) end
  file.tick()
end)

-- ---------------------------------------------------------------------------------------------------- twice a second
local nextTick, nextLine, nextTell = 0, 0, 0
local untold                                      -- an offence between two tellings: a turn is over in one look, and every second one was never heard (until 2026-12-31)
local course_left = 0                             -- seconds out of the car during a course
local quiet, ticks = {}, 0                        -- counters that have been seen quiet; looks at a wheel so far
local lastAt
local lane = load(vh.read_file("lane.lua"), "=lane")()(vh, ID)      -- do you really drive against the lane
local function tick(now)
  local dt = lastAt and math.min(1, (now - lastAt) / 1000) or 0
  lastAt = now
  tickAsked(now)
  local ped = me()
  local car = ped and n("PED::GET_VEHICLE_PED_IS_USING", ped, false)
  car = car and car ~= 0 and car or nil
  driving = car ~= nil and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == ped
  if not driving then
    limit, overSince, since, untold = nil, nil, {}, nil
    lane.look(nil, now)
    style.rest()
    if style.course() then
      course_left = (course_left or 0) + dt
      if course_left > 20 then course_left = 0; style.stop(nil) end
    end
    return
  end
  course_left = 0
  speed = n("ENTITY::GET_ENTITY_SPEED", car) or 0
  local r = read(ROAD, car, false)
  road = r and r >= 4 and r <= 70 and r or nil
  limit = cfg.source == 1 and road or cfg.fixed
  local allowed = limit * (1 + cfg.slack / 100)
  overSince = speed > allowed and (overSince or now) or nil
  -- the game's own counters: a reading under a second means it is happening now. One that has never read anything
  -- else since the part started is not believed: it has to be quiet once first
  local player = n("PLAYER::GET_PLAYER_INDEX")
  local fired
  ticks = ticks + 1
  lane.look(car, now)
  for _, c in ipairs(COUNTERS) do
    local key = c[1]
    local v = read(c[2], player)
    local now0 = v ~= nil and v >= 0 and v < 1000
    if not now0 then quiet[key] = true
    elseif not quiet[key] and ticks == 40 and cfg.measure then
      vh.log(string.format("traffic-law: the counter read as '%s' has read under a second (%d ms) for the first 20 seconds at a wheel: not used until it has been quiet once", c[3], v))
    end
    local hot = now0 and quiet[key] == true and speed > 3
    if key == "wrongway" then                       -- two witnesses: the counter alone is not enough (lane.lua)
      if not hot then lane.calm() elseif not lane.against(car, now) then hot = false end
    end
    if hot and not since[key] then
      since[key] = now
      counts[key] = (counts[key] or 0) + 1
      if not inMission() then style.down(key); if FINE[key] then style.wrong(key) end end
      if cfg.measure then vh.log(string.format("traffic-law: the counter read as '%s' fired (%d ms ago) at %.1f m/s", c[3], v, speed)) end
    elseif not hot then since[key] = nil end
    last[key] = v
    if hot and cfg["on_" .. key] and FINE[key] and now - since[key] >= c[4] then fired = fired or key end
  end
  if inMission() then                             -- a mission: the course ends, no line of it stays on the screen, and nobody writes a ticket
    if style.course() then style.stop(nil, "kept") end
  else
    local p = n("ENTITY::GET_ENTITY_COORDS", ped, true)
    style.tick(now, dt, speed, overSince ~= nil)
    if style.course() then style.tickCourse(now, {speed = speed, limit = limit, allowed = allowed, pos = p, dt = dt, heading = n("ENTITY::GET_ENTITY_HEADING", car) or 0})
    elseif p and (n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) or 0) == 0 then cameras.tick(now, p, speed, limit, allowed, function(what) return FINE[what] end, whose) end
    fired = fired or tickTurn(now, car)
  end
  if cfg.measure and now >= nextLine and speed > 3 then
    nextLine = now + 30000
    local parts = {}
    for _, c in ipairs(COUNTERS) do parts[#parts + 1] = c[1] .. " " .. tostring(last[c[1]]) end
    parts[#parts + 1] = "lane: " .. select(2, lane.read(car, now))
    vh.log(string.format("traffic-law: road limit %s m/s (the game said %s), you drive %.1f, the limit used is %.1f; counters in ms: %s",
      road and string.format("%.1f", road) or "none", tostring(r), speed, limit, table.concat(parts, ", ")))
  end
  untold = fired or untold
  if now >= nextTell then                           -- the limit is for everybody: Cruise control and others hear it, too
    nextTell = now + 1000
    vh.emit("road_limit", {limit = allowed, road = limit})      -- with the tolerance, and what the sign says
    if untold and supreme() then vh.emit("traffic_offence", {what = untold}) end
    untold = nil
  end
  if supreme() then return end                      -- its officers deal with it
  local what = overSince and now - overSince >= 3000 and (speed > allowed * 1.35 and "fast" or "speed") or fired
  if not what and cfg.on_drunk and speed > 4 and (read("PED::_GET_PED_DRUNKNESS", ped) or 0) >= 0.4 then what = "drunk" end
  if style.course() or inMission() then return end      -- the course has its own way with mistakes; a mission is the game's own business
  if what and not asked and now - lastTicket > 60000 and (n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) or 0) == 0 and copSees(ped, what == "speed" or what == "fast") then
    seen(ped, what, now)
    overSince = nil
  end
end
vh.on_frame(function()
  local now = vh.ticks()
  if now >= nextTick then nextTick = now + 500; tick(now) end
  if style.course() then style.line() end
  if cameras.flash() and vh.has("draw_rect") then vh.draw_rect(0, 0, 1, 1, 0xFFFFFF58) end
  if cfg.sign and driving and limit and vh.has("draw_rect") and not (vh.has("shown") and vh.shown("speed_limit")) then      -- the menu's speedometer has the sign
    local at = PLACES[cfg.place] or PLACES[2]
    local over = speed > limit * (1 + cfg.slack / 100)
    vh.draw_rect(at[2] - 0.022, at[3], 0.044, 0.062, over and 0xB02020E0 or 0x101418C8)
    vh.draw_text("LIMIT", at[2], at[3] + 0.006, 0.012, 0xFFFFFFC0, 1)
    vh.draw_text(tostring(shown(limit)), at[2], at[3] + 0.022, 0.026, 0xFFFFFFFF, 1)
  end
end)
vh.on("player_spawned", function() overSince, since, asked, lastAt = nil, {}, nil, nil; style.stop(nil, "kept"); cameras.hide() end)
vh.on_stop(function() style.stop(nil, "kept"); style.save(); cameras.hide() end)
function file.changed()                           -- the tickets as papers on the phone
  local list = {}
  file.docs(list)
  vh.emit("docs", {from = ID, list = list})
end
vh.on("docs_ask", file.changed)
vh.on("doc_do", function(_, v) if type(v) == "table" and v.from == ID then file.doc(v) end end)
local shownAt = nil
vh.every(5000, function()                         -- the markers follow you
  local ped = me()
  if not cfg.camera_map or not ped then if shownAt then shownAt = nil; cameras.hide() end return end
  local p = S.pos(ped)
  if shownAt and S.far(shownAt, p) < 400 then return end
  shownAt = p
  cameras.show(p)
end)

-- ---------------------------------------------------------------------------------------------------- page
local build
local function set(k, v) cfg[k] = v; save(); build() end
build = function()
  page:clear()
  page:section("Now")
  page:status("Limit here", function() return not driving and "you are not driving" or limit and (shown(limit) .. " " .. unit()) or "none" end)
  page:status("The road's own limit", function()
    return not driving and "-" or road and (shown(road) .. " " .. unit()) or "this road has none: the fixed limit counts"
  end)
  page:status("Who deals with it", function() return vh.better and vh.better.running("police-supremacy") and "Police Supremacy pulls you over" or "a ticket from this part" end)
  page:status("Tickets", function() return tickets .. " this session" end)
  page:section("The limit")
  page:choice("Limit from", {"The road you are on", "A fixed limit"}, cfg.source, function(i) set("source", i) end)
  page:help("The game knows a limit for most roads. Where it knows none, and on the second choice, the fixed limit counts.")
  local list, pick = {}, 1
  for i, v in ipairs(FIXED) do
    list[i] = string.format("%d mph / %d kph", math.floor(v * 2.23694 + 0.5), math.floor(v * 3.6 + 0.5))
    if math.abs(v - cfg.fixed) < 0.5 then pick = i end
  end
  page:choice("Fixed limit", list, pick, function(i) cfg.fixed = FIXED[i]; save() end)
  page:slider("Tolerance", 0, 30, 5, cfg.slack, function(v) cfg.slack = v; save() end, "%")
  page:help("How far over the limit you may be before it counts. Three seconds over it are an offence, a third more is speeding by far.")
  page:section("What else counts")
  for _, c in ipairs(COUNTERS) do
    local key = c[1]
    if FINE[key] then page:toggle(c[3], cfg["on_" .. key], function(v) set("on_" .. key, v) end) end
  end
  page:toggle("Driving drunk", cfg.on_drunk, function(v) set("on_drunk", v) end)
  page:help("The game keeps count of these itself, and it knows when you are drunk. If a ticket names the wrong thing, switch that row off and send the log.")
  page:toggle("The papers of the car", cfg.on_papers, function(v) set("on_papers", v) end)
  page:help("With Economy: a ticket also names a car that is not registered ($100) or not insured ($150), once a day of the game. The plate tells them.")
  page:status("Counted this session", function()
    local parts = {}
    for _, c in ipairs(COUNTERS) do if (counts[c[1]] or 0) > 0 then parts[#parts + 1] = c[3]:lower() .. " " .. counts[c[1]] end end
    return #parts > 0 and table.concat(parts, ", ") or "nothing yet"
  end)
  page:section("Speed cameras")
  page:toggle("Speed cameras", cfg.cameras, function(v) set("cameras", v) end)
  page:help("Thirty that always stand in the same places, and three that move every day of the game. Too fast past one: a flash, and one or two hours of the game later a letter with the fine and the points.")
  page:toggle("The flash on the screen", cfg.flash, function(v) set("flash", v) end)
  page:toggle("The nearest cameras on the map", cfg.camera_map, function(v) set("camera_map", v); shownAt = nil end)
  page:help("Four of the fixed ones, in orange. The moving ones are never shown.")
  page:status("Letters on their way", function() return tostring(#cameras.letters) end)
  file.rows(page)
  page:toggle("Tickets can be objected to", cfg.object, function(v) set("object", v) end)
  page:help("In testing. The points of a ticket wait until you accept it, until the next day is over, or until your objection is lost. Off: they count at once.")
  page:section("Points and how you drive")
  page:status("Your points", function() return tostring(points()) end)
  page:status("Without an offence", function() local d = math.max(0, S.day() - (my.last or S.day())); return d .. " of 7 days" end)
  page:help("Seven days of the game without an offence take three points off. So does the course, and it takes four.")
  page:status("How you drive", function() return math.floor(style.my.score + 0.5) .. " of 100, " .. style.word() end)
  page:help("Every clean minute lifts it. Near misses, crashes, hard braking and speeding pull it down. From 80 on a letter costs a fifth less, under 35 a fifth more. Other mods hear it, too.")
  page:status("Driving course", function() local c = style.course(); return c and "exercise " .. c.no .. " of 3, mistakes: " .. c.mistakes or my.course and "ordered by the court, until in " .. math.max(0, my.course.till - S.day()) .. " days" or "not running" end)
  page:action("Start the driving course ($300)", function() startCourse(false) end)
  page:help("Three exercises on a road of your choice: an emergency stop, 40 seconds at the limit, 12 metres backwards. Three mistakes and it is failed. A course the court ordered costs nothing.")
  page:action("Leave the driving course", function() style.stop(nil) end)
  page:action("Try it: the course without fee and points", function() startCourse(true) end)
  page:toggle("Turning without an indicator", cfg.on_turn, function(v) set("on_turn", v) end)
  page:help("In testing. Give the indicators of Car care two keys: it tells when one is on. Without that part this does not count.")
  page:section("On the screen")
  page:toggle("Show the limit while driving", cfg.sign, function(v) set("sign", v) end)
  local places = {}
  for i, p in ipairs(PLACES) do places[i] = p[1] end
  page:choice("Where", places, cfg.place, function(i) cfg.place = i; save() end)
  page:help("The sign turns red while you are over the limit.")
  page:section("For testers")
  page:toggle("Write the readings to the log", cfg.measure, function(v) set("measure", v) end)
  page:help("Every 30 seconds of driving: the road's limit, your speed and all six counters, and a line whenever a counter fires.")
  page:info("Fines: speeding $" .. FINE.speed .. ", by far $" .. FINE.fast .. ", red light $" .. FINE.redlight .. ", against the traffic $" .. FINE.wrongway .. ", pavement $" .. FINE.pavement .. ", hitting a vehicle $" .. FINE.hitcar .. "; double the second time in ten minutes, a star the third time.")
end
build()
