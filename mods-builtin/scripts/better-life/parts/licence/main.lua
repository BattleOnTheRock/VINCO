-- Licence and wallet: a driving licence you earn (theory, lessons, a test drive), with points, a probation, courses and an end, and a
-- wallet on the phone with your ID card and everything the other parts know about you. Built-in mod of VINCO (PolyForm Noncommercial
-- 1.0.0). In testing: nothing of it has been seen in the game yet.
--   school.lua      theory, lessons and the test drive; questions.lua and book.lua: the rules in words
--   wallet.lua      the app, and what this part says in Documents, Browser and Contacts
-- Nobody is locked out of a car: only what an officer makes of it differs. Until you have chosen, this part says nothing to the others
-- and Economy keeps your licences as before. From then on it answers "licence_ask" with "licence", every ten seconds and after each change:
--   kinds      {car, boat, pilot, gun = "valid", "none", "suspended", "expired"}; car: the licence for what you drive on the road just now
--   classes    the same with car, bike and heavy apart; need, allowed: what the vehicle at your hands asks for, and whether you may
--   points, limit, till (a day), name, id_card, card = "here", "lost" or "paper", forged = {car, gun}, lesson, probation, suspended (days)
-- It takes "licence_set" {points, suspend = days, kind, why}, "points", "points_gone", "forged", "forged_found" and "verdict", and tells
-- "paper_shown" {kind, state, forged, card, name, points} when you hold one of your papers out.

local ID = "licence"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local function n(name, ...) return vh.native(name, ...) end
local function log(...) vh.log("licence: " .. string.format(...)) end
local cfg = {valid = 2, classes = true, probation = true, lose = true, examiner = true, remind = true, fine = true, wallet = true}      -- filled below
local page, lessons = vh.page("Licence and wallet"), vh.page("Driving school")

local ORDER = {"car", "bike", "heavy", "boat", "pilot", "gun"}
local ROAD = {car = true, bike = true, heavy = true}
local CLASSES = {
  car = {name = "Driving licence", short = "Car", letter = "D", allows = "Cars and vans"},
  bike = {name = "Motorcycle licence", short = "Motorcycle", letter = "M", allows = "Motorcycles"},
  heavy = {name = "Lorry and bus licence", short = "Lorry and bus", letter = "C", allows = "Lorries and buses"},
  boat = {name = "Boating licence", short = "Boat", letter = "B", allows = "Everything on the water"},
  pilot = {name = "Pilot licence", short = "Aircraft", letter = "P", allows = "Planes and helicopters"},
  gun = {name = "Gun permit", short = "Gun permit", letter = "G", allows = "Carrying a weapon"},
}
local PRICE = {theory = 20, lesson = 25, car = 48, bike = 60, heavy = 120, boat = 60, pilot = 400, gun = 97, course = 120, renew = 25, card = 40}
local LIMIT, LIMIT_NEW, BAN, PROBATION, FADE = 12, 6, 7, 14, 7      -- points; days
local COURSE_POINTS, COURSE_EVERY, COURSE_BAN, COURSE_DAYS = 4, 14, 3, 7
local VALID = {14, 28, 56, false}                 -- days; false: it never runs out
local FINE, LOSE = 150, 6                         -- dollars without any police mod; one death in six costs the card
-- What an officer writes down, as Traffic rules, Police Supremacy and City traffic have it: for the book only.
local COSTS = {{"Speeding", 150, 3}, {"Speeding by far", 400, 4}, {"A red light", 250, 3}, {"Against the traffic", 200, 2}, {"On the pavement", 150, 2}, {"The phone at the wheel", 200, 1},
               {"No seat belt", 100, 0}, {"Drink-driving", 600, 6}, {"Hitting a car", 250, 3}, {"Hitting somebody", 500, 6}, {"Reckless driving", 250, 4}, {"No valid licence", 300, 0},
               {"No registration", 100, 0}, {"No insurance", 150, 0}, {"No gun permit", 250, 0}, {"A forged paper", 500, 0}, {"A stolen car", 750, 0}}

-- ---------------------------------------------------------------- what drives what
-- The game has no question for the class of a vehicle, so its name decides (VINCO_ModelNames.tsv); a boat it knows itself, and what is
-- high up flies. A name nobody knows is a car.
local function set(words) local t = {}; for w in words:gmatch("%S+") do t[w] = true end return t end
local BY_NAME = {
  bike = set("alvinov1 aphid avarus carbonrs cliffhanger double enduro erode esskey fcr lectro lombike manchez nightblade2 nimbe pulsebike ragno sanchez sfb1000 sovereign107 zombieb"),
  free = set("bmx cruiser scorcher tribike wheelchair mobilityscooter eboost caddy caddy2 golfcarthotrod"),
  heavy = set("airbus bus2 bus2_dmg bus2_frag coach rentalbus benson biff dump hauler mule packer phantom3 rubble tiptruck"),
  pilot = set("jet jet2 duster duster2 dzy200 dzy80 dodo mallard mammatus nimbus shamal 216cstreamer buzzard maverick seasparrow supervolito swift volatus polmav cargobob valkyrie lazer"),
}
local known = {}
local function high(v) local ok, h = pcall(n, "ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", v, false); return ok and type(h) == "number" and h or 0 end
local function classOf(v)
  local key = vh.model_key(v) or 0
  if not known[key] then
    local name = tostring((vh.model_name(key)) or ""):lower()
    name = name:match("%(([%w_]+)%)$") or name
    local ok, boat = pcall(n, "VEHICLE::IS_THIS_MODEL_A_BOAT", key)
    known[key] = ok and boat == true and "boat" or "car"
    for class, names in pairs(BY_NAME) do if names[name] then known[key] = class end end
    log("%s counts as %s", name ~= "" and name or "a vehicle without a name", known[key])
  end
  return known[key] == "car" and high(v) > 20 and "pilot" or known[key]
end
local function wheel()                            -- the vehicle you steer and the licence it needs ("free": none), or nil
  local p = S.me()
  local v = p and S.car(p)
  if not v or n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1) ~= p then return nil end
  local class = classOf(v)
  if not cfg.classes and (class == "bike" or class == "heavy") then class = "car" end
  return v, class
end

-- ---------------------------------------------------------------- one drawer for each character
local who, my
local function fresh()
  return {lic = {}, fake = {}, hold = {}, points = 0, fade = 0, probation = 0, days = 0, theory = {}, credit = {}, lessons = {}, lastCourse = -99, card = "here", paper = 0, gunDays = 0, seen = S.day()}
end
local function save() if who then vh.store.set("who_" .. who, my) end end
local function enter(ped)                         -- another model than the two of the story keeps the drawer that is open
  local name = tostring((vh.model_name(vh.model_key(ped) or 0)) or ""):lower()
  local now = name:find("lucia", 1, true) and "lucia" or name:find("jason", 1, true) and "jason" or who or "you"
  if now == who then return end
  who, my = now, fresh()
  local s = vh.store.get("who_" .. now, nil)
  if type(s) == "table" then for k, v in pairs(s) do if my[k] == nil or type(my[k]) == type(v) then my[k] = v end end end
end
local function mission() return vh.has("mission") and vh.mission() == true end
local function days(d) return d == 1 and "1 day" or d .. " days" end
local function heldFor(k) return my and my.hold[ROAD[k] and "road" or k] or 0 end
local function status(k)
  if not my or not my.mode then return "valid" end
  local l = my.lic[k]
  if not l then return "none" end
  if heldFor(k) > 0 or ROAD[k] and my.course == 0 then return "suspended" end
  if l.left and l.left <= 0 then return "expired" end
  return "valid"
end
local function limit() return my.probation > 0 and LIMIT_NEW or LIMIT end
local function holder() return my and my.name or who == "lucia" and "Lucia" or who == "jason" and "Jason" or "You" end

-- ---------------------------------------------------------------- money and letters
local econ, econAt = nil, -1e9
vh.on("economy", function(_, v) if type(v) == "table" then econ, econAt = v, vh.ticks() end end)
local function economy() return vh.ticks() - econAt < 15000 and econ or nil end
local function pay(sum, what)                     -- a bill with Economy, else out of the wallet at once. The sum, or nil
  local cost = S.cost(sum)
  if economy() then
    vh.emit("bill", {from = "Motor vehicle office", what = what, amount = cost, kind = "licence"})
    return cost
  end
  local ok, why = vh.cash_take(cost)
  if not ok then vh.notify("Motor vehicle office: not paid, " .. tostring(why)); return nil end
  return cost
end
local function letter(subject, text, path)
  vh.emit("mail", {from = ID, sender = "Motor vehicle office", subject = subject, text = text, app = "licence.wallet", path = path or ""})
end

local H = {n = n, S = S, cfg = cfg, log = log, high = high, wheel = wheel, status = status, heldFor = heldFor, pay = pay, save = save, limit = limit, holder = holder, days = days, economy = economy,
           ROAD = ROAD, ORDER = ORDER, CLASSES = CLASSES, PRICE = PRICE, COSTS = COSTS, COURSE_EVERY = COURSE_EVERY, mission = mission}
function H.my() return my end
function H.who() return who end
local school = load(vh.read_file("school.lua"), "=school")()(vh, S, H)
H.school = school

-- ---------------------------------------------------------------- what the others hear
local toldAt = -1e9
local function tell()
  toldAt = vh.ticks()
  if not my or not my.mode then return end        -- not chosen yet: Economy goes on as before
  local v, need = wheel()
  local classes, learning, off = {}, school.learning(v), mission()
  for _, k in ipairs(ORDER) do classes[k] = status(k) end
  local kinds = {car = classes[ROAD[need] and need or "car"], boat = classes.boat, pilot = classes.pilot, gun = classes.gun}
  if learning then kinds[ROAD[need] and "car" or need == "boat" and "boat" or "pilot"] = "valid" end      -- with the examiner you may
  if off then for k in pairs(kinds) do kinds[k] = "valid" end end                                       -- in a mission it never matters
  local l = my.lic.car
  vh.emit("licence", {kinds = kinds, classes = classes, need = need, allowed = not v or need == "free" or learning or off or classes[need] == "valid", points = my.points, limit = limit(),
    till = l and l.left and S.day() + l.left or nil, id_card = true, name = holder(), card = my.card, forged = {car = my.fake.car == true, gun = my.fake.gun == true}, lesson = learning or nil,
    probation = my.probation > 0 and my.probation or nil, suspended = heldFor("car") > 0 and heldFor("car") or nil})
end
H.tell = tell
local function changed() save(); tell() end
H.changed = changed

-- ---------------------------------------------------------------- have it, or earn it
local function has(k) return {since = my.days, left = VALID[cfg.valid] or nil} end
local function choose(mode, quiet)                -- "have", "earn", or nil: as before this mod
  if not my then return end
  local e, before = economy(), my.mode
  local p, raw = e and type(e.papers) == "table" and e.papers or nil, e and type(e.licences) == "table" and e.licences or nil
  local name = my.name
  school.halt()
  my = fresh()
  my.name, my.mode, my.asked = name, mode, true
  if mode then
    -- What Economy has written down for boats, aircraft and weapons stays. An older Economy does not say it: then nobody loses anything.
    local function was(k)
      if raw then return raw[k] ~= nil and raw[k] ~= false end
      if k == "gun" and p and not before then return p.gun == true and not p.forged_gun end
      return e ~= nil or mode == "have"
    end
    for _, k in ipairs({"boat", "pilot", "gun"}) do if was(k) then my.lic[k] = {since = my.days} end end
    if p and p.forged_gun then my.lic.gun, my.fake.gun = nil, true end
  end
  if mode == "have" then
    for k in pairs(ROAD) do my.lic[k] = {since = my.days} end
    my.points = math.max(0, math.floor(tonumber(raw and raw.points or p and p.points) or 0))
    local held = tonumber(raw and raw.suspended) or p and p.suspended and not before and BAN or 0
    if held > 0 then my.hold.road = math.floor(held) end
  elseif mode == "earn" and p and p.forged then my.fake.car = true end
  changed()
  log("%s: %s, Economy %s", who, mode or "as before", raw and "says it all" or e and "is there" or "is not there")
  if quiet then return end
  vh.notify(mode == "have" and "Licence and wallet: you have your licence, nothing changes" or mode == "earn" and "Licence and wallet: the driving school is open, on your phone and on the mod's page"
            or "Licence and wallet: everything as before this mod")
end
H.choose = choose
local function sure()                             -- from having it to earning it: what you have is gone then
  if not my or my.mode == "earn" then return vh.notify("Licence and wallet: you are at it already") end
  if not my.mode then return choose("earn") end
  vh.decide{title = "Earn your licence", text = "Your driving licence is handed in and you start again at the driving school. You can take it back here at any time.", confirm = "Hand it in", cancel = "Keep it",
    on_answer = function(id) if id then choose("earn") end end}
end
H.sure = sure
local function ask()                              -- once for each character, when nothing else is going on
  S.called()
  my.asked = true
  save()
  vh.decide{title = "Your driving licence", text = "Do you have one, or do you want to earn it? Without one you can still drive, only the police see it differently.", note = "You can change your mind on the mod's page.",
    options = {{id = "have", text = "I have one already"}, {id = "earn", text = "I want to earn it"}}, confirm = "That's it", cancel = "Later", seconds = 90,
    on_answer = function(id) if id then choose(id) end end}
end

-- ---------------------------------------------------------------- points, suspension, courses
local function suspend(d, kind, why)
  local slot = ROAD[kind or "car"] and "road" or kind
  if slot ~= "road" and not CLASSES[slot] then return end
  my.hold[slot] = math.max(my.hold[slot] or 0, d)
  local name = CLASSES[slot == "road" and "car" or slot].name
  letter("Your licence is suspended", string.format("%s: suspended for %d days. %s. Whoever drives all the same drives without a licence.", name, my.hold[slot], why or "The office has decided it"), slot == "road" and "points" or "class:" .. slot)
  vh.notify(string.format("%s: suspended for %d days", name, my.hold[slot]))
  S.deed("licence_suspended", {points = 0})
  log("%s suspended for %d days: %s", slot, my.hold[slot], why or "-")
end
local recent = {}                                 -- Police Supremacy tells the same points twice, as "points" and as "licence_set"
local function addPoints(by, from)
  if not my or not my.mode or by == 0 or mission() then return end
  local now = vh.ticks()
  if by > 0 then
    for i = #recent, 1, -1 do
      local r = recent[i]
      if now - r.at > 1500 then table.remove(recent, i)
      elseif r.by == by and r.from ~= from then table.remove(recent, i) return end
    end
    recent[#recent + 1] = {by = by, from = from, at = now}
  end
  if not (my.lic.car or my.lic.bike or my.lic.heavy or my.fake.car) or heldFor("car") > 0 then return end
  local was = my.points
  my.points = math.min(99, math.max(0, my.points + by))
  if by > 0 then my.fade = 0 end
  log("points: %d, now %d of %d", by, my.points, limit())
  if my.points >= limit() then suspend(BAN, "car", string.format("You have %d points", my.points))
  elseif by > 0 and my.points >= limit() - 3 and was < limit() - 3 then
    letter("Your points", string.format("You have %d of %d points. A driving course takes %d of them away.", my.points, limit(), COURSE_POINTS), "points")
  end
  changed()
end
function H.courseWhy()
  if not my or not my.mode then return "First choose: have one, or earn it" end
  if my.courseOpen then return nil end
  if my.points < 1 and heldFor("car") == 0 and not my.course then return "You have no points" end
  local wait = my.lastCourse + COURSE_EVERY - my.days
  if wait > 0 and not my.course then return string.format("The next one in %d days", wait) end
end
function H.courseFree() return my and (my.courseOpen or my.course and my.course > 0) and true or false end      -- the one of the court, in time
function H.course()                               -- paid once; the five questions can be tried again until they are right
  local why = H.courseWhy()
  if why then return false, why end
  local z = school.quiz()
  if z and z.kind ~= "practice" then return false, "One thing after the other" end
  if not my.courseOpen then
    if not H.courseFree() and not pay(PRICE.course, "driving course") then return false end
    my.courseOpen = true
    save()
  end
  school.course()
  return true
end
function H.courseDone(ok)
  if not my then return end
  if not ok then return vh.notify("Driving school: not enough right ones. Read up and try the questions again, free of charge") end
  my.courseOpen, my.course, my.lastCourse = nil, nil, my.days
  my.points = math.max(0, my.points - COURSE_POINTS)
  if heldFor("car") > 0 then
    my.hold.road = math.max(0, my.hold.road - COURSE_BAN)
    if my.hold.road == 0 then my.points = 0 end
  end
  S.undate("course")
  vh.emit("course_done", {from = "licence", points = COURSE_POINTS})      -- Traffic rules has a course of its own: one of them settles the court
  vh.note{kind = "receipt", title = "Driving course done", text = string.format("You now have %d of %d points.", my.points, limit()), seconds = 8}
  changed()
end

-- ---------------------------------------------------------------- the results of the school
function H.theoryDone(class, ok)
  if not my then return end
  if ok then my.theory[class] = my.days end
  local r = school.result()
  vh.note{kind = ok and "receipt" or "alarm", title = ok and "Theory test passed" or "Theory test failed", text = string.format("%d of %d right.", r.right, r.total) .. (ok and " Now for the test drive." or " Eight are needed. The book helps."), seconds = 8}
  save()
end
local function grant(class)
  local first = ROAD[class] and not (my.lic.car or my.lic.bike or my.lic.heavy)
  my.lic[class], my.fake[class], my.credit[class] = has(class), nil, nil
  if first then
    my.points, my.fade = 0, 0
    if cfg.probation and not my.old then my.probation = PROBATION end
    my.old = true
  end
  if ROAD[class] and my.card ~= "lost" then my.card, my.paper = "paper", math.max(1, my.paper) end
end
function H.driveDone(r, ok, why, broken)
  if not my then return end
  my.sheet = {class = r.class, kind = r.kind, ok = ok == true, broken = broken == true or nil, why = why, day = my.days, tasks = r.sheet, wrong = r.wrong, metres = math.floor(r.way), seconds = (vh.ticks() - r.since) // 1000}
  if broken then
    if r.kind == "test" then my.credit[r.class] = true end
    vh.notify(r.kind == "test" and "Driving test broken off: " .. why .. ". The next one is free" or "Lesson broken off: " .. why)
  elseif r.kind == "lesson" then
    local id = r.plan[1]
    if ok and #r.wrong == 0 then my.lessons[r.class .. "." .. id] = true end
    vh.note{kind = ok and #r.wrong == 0 and "receipt" or "info", title = "The lesson is over", text = not ok and "Broken off: " .. why or #r.wrong == 0 and "That was good. You can do this one." or "Once more would do you good.", seconds = 8}
  elseif ok then
    grant(r.class)
    vh.note{kind = "receipt", title = "Driving test passed", text = CLASSES[r.class].name .. ". It is in your wallet.", seconds = 12}
    letter("Congratulations", "You passed. Your licence is in the wallet on your phone, the card comes by post tomorrow. Have a safe journey.", "lic")
    S.deed("licence", {points = 1})
  else vh.note{kind = "alarm", title = "Driving test failed", text = why .. ". The sheet in your wallet says more.", seconds = 10} end
  changed()
end

-- ---------------------------------------------------------------- renewing, a new card, the gun permit
function H.renew(k)
  local l = my and my.lic[k]
  if not l or not l.left or not pay(PRICE.renew, "licence renewed") then return end
  l.left = VALID[cfg.valid] or nil
  S.undate("renew." .. k)
  vh.notify("Motor vehicle office: your licence is renewed")
  changed()
end
function H.loseCard(how)
  if not my or my.card == "lost" then return end
  my.card, my.paper = "lost", 0
  log("the card is lost: %s", how)
  vh.notify("Your licence card is gone. Order a new one in your wallet")
  changed()
end
function H.newCard()
  if not my or my.card ~= "lost" or not pay(PRICE.card, "a new licence card") then return end
  my.card, my.paper = "paper", 3
  vh.notify("Motor vehicle office: here is a provisional paper. The new card comes in three days")
  changed()
end
local record, recordAt = nil, -1e9
vh.on("record", function(_, v) if type(v) == "table" then record, recordAt = v, vh.ticks() end end)
function H.gunWhy()
  if not my or not my.mode then return "First choose: have one, or earn it" end
  if status("gun") ~= "none" then return "You have it" end
  if my.gunDays > 0 then return "They are checking your past" end
  if S.me() and n("PLAYER::GET_PLAYER_WANTED_LEVEL", S.me()) > 0 then return "Not while the police are after you" end
  if record and vh.ticks() - recordAt < 600000 and (record.warrant or (tonumber(record.open) or 0) > 0) then return "Pay your fines first" end
end
function H.applyGun()
  local why = H.gunWhy()
  if why then return vh.notify("Motor vehicle office: " .. why) end
  if not pay(PRICE.gun, "gun permit") then return end
  my.gunDays = 1
  save()
  vh.notify("Motor vehicle office: we check your past. You hear from us tomorrow")
end
function H.rename(text)                           -- the name on the cards; the Windows name is never asked for
  text = tostring(text or ""):gsub("%c", ""):gsub("^%s+", ""):gsub("%s+$", "")
  while #text > 28 or #text > 0 and not utf8.len(text) do text = text:sub(1, -2) end
  my.name = text ~= "" and text or nil
  changed()
end

-- ---------------------------------------------------------------- a day goes by
local function remindDates()
  if not my or not my.mode then return end
  for _, k in ipairs(ORDER) do
    local l = my.lic[k]
    if l and l.left and l.left > 0 and l.left <= 3 then S.date("renew." .. k, "Renew: " .. CLASSES[k].name, S.day() + l.left, 12) end
  end
  if my.course and my.course > 0 then S.date("course", "Last day for the driving course", S.day() + my.course, 12) end
end
local function newDay()
  my.days = my.days + 1
  for _, k in ipairs(ORDER) do
    local l = my.lic[k]
    if l and l.left and l.left > 0 then
      l.left = l.left - 1
      if l.left == 3 and cfg.remind then
        letter("Your licence runs out", string.format("%s: it is valid for %d more days. You renew it in your wallet for a small fee, without a test.", CLASSES[k].name, 3), "class:" .. k)
        vh.notify(CLASSES[k].name .. ": runs out in 3 days")
      elseif l.left == 0 then
        letter("Your licence has run out", CLASSES[k].name .. ": it is not valid any more. You can still renew it in your wallet, without a test.", "class:" .. k)
        vh.notify(CLASSES[k].name .. ": has run out")
      end
    end
  end
  for slot, d in pairs(my.hold) do
    if d > 0 then
      my.hold[slot] = d - 1
      if d == 1 then
        if slot == "road" then my.points, my.fade = 0, 0 end
        letter("You may drive again", "The time is over. Your licence counts again, and you start at zero points.", "lic")
        vh.notify("Motor vehicle office: your licence counts again")
      end
    end
  end
  if my.probation > 0 then
    my.probation = my.probation - 1
    if my.probation == 0 then vh.notify("Motor vehicle office: your probation is over. From now on twelve points count") end
  end
  if my.paper > 0 then
    my.paper = my.paper - 1
    if my.paper == 0 and my.card == "paper" then my.card = "here"; letter("Your card", "Here is your licence card. Put it away safely.", "lic") end
  end
  if my.points > 0 and heldFor("car") == 0 then
    my.fade = my.fade + 1
    if my.fade >= FADE then my.points, my.fade = my.points - 1, 0 end
  end
  if my.gunDays > 0 then
    my.gunDays = my.gunDays - 1
    if my.gunDays == 0 then
      my.lic.gun, my.fake.gun = {since = my.days}, nil
      letter("Your gun permit", "Your past was checked and nothing speaks against it. The permit is in your wallet.", "class:gun")
      vh.notify("Motor vehicle office: your gun permit is there")
    end
  end
  if my.course and my.course > 0 then
    my.course = my.course - 1
    if my.course == 0 then letter("The driving course", "You have not taken the course. Until you have, your driving licence does not count.", "points") end
  end
  remindDates()
end
local function calendar()                         -- another save is another day: only one to three days on are days that went by
  local by = S.day() - my.seen
  if by == 0 then return end
  my.seen = S.day()
  if my.mode and by >= 1 and by <= 3 then for _ = 1, by do newDay() end; log("day %d", my.days) end
  changed()
end

-- ---------------------------------------------------------------- the others
vh.on("licence_ask", tell)
vh.on("course_done", function(_, v)                -- the exercises of Traffic rules: they send "points_gone" themselves
  if type(v) ~= "table" or v.from == "licence" or not my or not my.mode then return end
  my.course, my.lastCourse = nil, my.days
  S.undate("course")
  changed()
end)
vh.on("points", function(_, v) if type(v) == "table" then addPoints(math.floor(tonumber(v.points) or 0), "points") end end)
vh.on("points_gone", function(_, v) if type(v) == "table" then addPoints(-math.abs(math.floor(tonumber(v.points) or 0)), "points_gone") end end)
local bannedAt = -1e9
vh.on("licence_set", function(_, v)
  if type(v) ~= "table" or not my or not my.mode or mission() then return end
  addPoints(math.floor(tonumber(v.points) or 0), "licence_set")
  local d = math.floor(tonumber(v.suspend) or 0)
  if d > 0 then
    bannedAt = vh.ticks()
    suspend(math.min(60, d), type(v.kind) == "string" and v.kind or "car", type(v.why) == "string" and #v.why > 0 and v.why:sub(1, 1):upper() .. v.why:sub(2, 80) or nil)
    changed()
  end
end)
vh.on("verdict", function(_, v)                   -- Court says "licence_set" itself; if it does not, its verdict counts
  if type(v) ~= "table" or not my or not my.mode then return end
  if v.result == "driving_ban" then
    local d, at = math.floor(tonumber(v.days) or BAN), vh.ticks()
    vh.after(1500, function() if my and my.mode and d > 0 and bannedAt < at - 1500 then suspend(math.min(60, d), "car", "The court has decided it"); changed() end end)
  elseif v.result == "course" and (my.lic.car or my.lic.bike or my.lic.heavy) then
    my.course = math.max(2, math.min(14, math.floor(tonumber(v.days) or COURSE_DAYS)))
    letter("A driving course", string.format("The court has ordered a driving course. Take it within %d days, else your licence does not count until you have. It costs you nothing until then.", my.course), "points")
    remindDates()
    changed()
  end
end)
vh.on("forged", function(_, v)                    -- from the back room: it looks like any other, only the wallet says what it is
  if type(v) ~= "table" or not my or not my.mode or v.what ~= "car" and v.what ~= "gun" or status(v.what) == "valid" then return end
  my.fake[v.what] = true
  if v.what == "car" then my.card, my.paper = "here", 0 end
  log("a forged paper: %s", v.what)
  changed()
end)
vh.on("forged_found", function(_, v)
  if type(v) ~= "table" or not my or not my.mode or not my.fake[v.what] then return end
  my.fake[v.what] = nil
  letter("A forged paper", "The paper you showed was never issued by us. It has been destroyed. The real one is still to be had, the usual way.", v.what == "car" and "school" or "class:gun")
  changed()
end)
local policeAt, fined = -1e9, nil
vh.on("police_supremacy", function() policeAt = vh.ticks() end)
vh.on("wanted_changed", function(_, v)            -- alone, without Economy and Police Supremacy: a small fine, once a day
  if type(v) ~= "table" or not cfg.fine or not my or not my.mode or (v.was or 0) > 0 or (v.level or 0) < 1 or mission() or economy() or vh.ticks() - policeAt < 15000 or fined == my.days then return end
  local at, need = wheel()
  if not at or need == "free" or school.learning(at) or status(need) == "valid" then return end
  fined = my.days
  local sum = math.min(S.cost(FINE), vh.cash() or 0)
  if sum > 0 and vh.cash_take(sum) then vh.notify("Police: no valid licence, $" .. sum) end
end)
vh.on("day_ask", function()                       -- the morning report of Home and sleep: only when there is something to say
  if not my or not my.mode then return end
  local l = my.lic.car
  local text = heldFor("car") > 0 and "suspended for " .. days(heldFor("car")) or my.card == "lost" and "your card is lost" or l and l.left and l.left < 1 and "it has run out" or l and l.left and l.left <= 3 and "runs out in " .. days(l.left)
  if text then vh.emit("day_line", {from = "Licence", text = text}) end
end)
vh.on("date_ask", remindDates)
local died = false
vh.on("player_died", function() died = true end)
vh.on("player_spawned", function()
  school.cancel()
  local p = S.me()
  if p then enter(p) end
  if died and my and my.mode == "earn" and cfg.lose and my.card == "here" and (my.lic.car or my.lic.bike or my.lic.heavy) and math.random(LOSE) == 1 then H.loseCard("after a death") end
  died = false
  tell()
end)
for _, e in ipairs({"entered_vehicle", "left_vehicle"}) do vh.on(e, function() vh.after(700, tell) end) end      -- once you sit

-- ---------------------------------------------------------------- the pages
local WORD = {valid = "valid", none = "none", suspended = "suspended", expired = "run out"}
local function start(ok, why) if ok then return true end if why then vh.notify("Driving school: " .. why) end end
H.WORD, H.start = WORD, start
local wallet = load(vh.read_file("wallet.lua"), "=wallet")()(vh, S, H)
page:info("In testing: nothing of it has been seen in the game yet. Without a licence you can still drive, only the police see it differently.")
page:status("Your licence", function()
  if not my or not my.mode then return "not chosen yet" end
  return WORD[status("car")] .. (heldFor("car") > 0 and ", " .. days(heldFor("car")) or "")
end)
page:status("Points", function() return my and my.mode and string.format("%d of %d", my.points, limit()) or "-" end)
page:status("What you drive now", function()
  local v, need = wheel()
  if not v then return "none" end
  if need == "free" then return "needs no licence" end
  return CLASSES[need].name .. ": " .. WORD[status(need)]
end)
page:action("I have a licence already", function() choose("have") end)
page:help("Nothing changes: you may drive everything as before. Points and suspensions still count. What Economy knows about boats, aircraft and weapons stays.")
page:action("I want to earn my licence", sure)
page:help("You start without one: theory, lessons if you like, and a test drive. You can go back at any time.")
page:action("As before this mod", function() choose(nil) end)
page:help("This part keeps quiet, and Economy looks after your licences again.")
page:link("Driving school", lessons)
page:help("Theory, lessons and tests without the phone.")
for k, v in pairs(page:settings({
  {id = "valid", section = "Settings", label = "A new licence is valid for", options = {"14 days", "28 days", "56 days", "ever"}, default = 2, help = "Game days, for licences you earned here. Three days before the end a letter comes. Renewing needs no test."},
  {id = "classes", label = "Classes for motorcycles and lorries", default = true, help = "Off: the driving licence is good for everything on the road."},
  {id = "probation", label = "Probation for new drivers", default = true, help = "For the first 14 days six points are enough to lose the licence, afterwards twelve."},
  {id = "examiner", label = "An examiner sits beside you", default = true, help = "In a car or a lorry with a free seat. Off, or when nobody can be placed: only the line at the top. It needs SETTINGS > Labs > experimental spawning."},
  {id = "lose", label = "The card can get lost", default = true, help = "Now and then after you died, only when you earn your licence here. A new one is a matter of a minute."},
  {id = "remind", label = "Warn before it runs out", default = true},
  {id = "fine", label = "A fine without other police mods", default = true, help = "Only when neither Economy nor Police Supremacy is on: $150 when the police come after you at the wheel and you have no licence, once a day."},
  {id = "wallet", label = "Wallet on the phone", default = true},
}, function(id, value)
  cfg[id] = value
  if id == "wallet" then wallet.app(value) end
  tell()
end)) do cfg[k] = v end
wallet.app(cfg.wallet)

local pick = {class = 1, task = 1}
local NAMES = {}
for i, k in ipairs({"car", "bike", "heavy", "boat", "pilot"}) do NAMES[i] = CLASSES[k].short end
local function class() return ORDER[pick.class] end
local LESSONS, TASK_IDS = {}, school.PLAN.car
for i, id in ipairs(TASK_IDS) do LESSONS[i] = school.TASKS[id].name end
lessons:status("Now", function()
  local r, z = school.run(), school.quiz()
  return r and (r.kind == "test" and "a test drive" or "a lesson") or z and "questions" or "nothing"
end)
lessons:choice("Licence", NAMES, 1, function(i) pick.class = i end)
lessons:status("What is missing", function()
  local k = class()
  local why = not (ROAD[k] and my and my.mode and not my.theory[k] and status(k) ~= "valid" and heldFor(k) == 0) and school.why(k, "test")
  return why or ROAD[k] and my and not my.theory[k] and "The theory" or "Only the test drive"
end)
lessons:action("Take the theory test ($" .. PRICE.theory .. ")", function()
  if not ROAD[class()] then return vh.notify("Driving school: there is no theory test for this one") end
  if start(school.theory(class())) then school.ask() end
end)
lessons:help("Ten questions, eight have to be right. Afterwards you see what would have been right. The same questions are in the wallet on your phone.")
lessons:action("Go on with the questions", function() if school.quiz() then school.ask() else vh.notify("Driving school: no questions are open") end end)
lessons:action("Take the test drive", function() start(school.start(class(), "test")) end)
lessons:help("Car $48, motorcycle $60, lorry and bus $120, boat $60, aircraft $400. Sit at the wheel, stand still and close the menu.")
lessons:choice("Lesson", LESSONS, 1, function(i) pick.task = i end)
lessons:action("Take this lesson ($" .. PRICE.lesson .. ")", function()
  local k = class()
  local id = ROAD[k] and TASK_IDS[pick.task] or school.PLAN[k][1]
  if id == "turn" and k == "heavy" then return vh.notify("Driving school: not with a lorry") end
  start(school.start(k, "lesson", id))
end)
lessons:help("One task of the test on its own, as often as you like. Nobody fails a lesson.")
lessons:action("Take the driving course ($" .. PRICE.course .. ")", function() if start(H.course()) then school.ask() end end)
lessons:help("Five questions, four have to be right. It takes four points away, once in 14 days. A suspension gets three days shorter.")
lessons:action("Stop the test or the lesson", function() if school.run() then school.stop() elseif school.quiz() then school.quit() else vh.notify("Driving school: nothing is running") end end)

-- ---------------------------------------------------------------- the slow round
local started = vh.ticks()
vh.every(2000, function()
  local p = S.me()
  if not p or vh.paused() then return end
  enter(p)
  calendar()
  if vh.ticks() - toldAt >= 10000 then tell() end
  wallet.badge()
  if my.mode or my.asked or vh.ticks() - started < 12000 then return end      -- Economy has spoken by now if it is there
  local e = economy()
  local raw, papers = e and e.licences, e and e.papers
  local there = type(raw) == "table" and raw.car or type(raw) ~= "table" and type(papers) == "table" and papers.licence and not papers.forged
  if there then
    choose("have", true)
    return vh.notify("Licence and wallet: your licence is in the wallet on your phone now, nothing else changes")
  end
  if not S.car(p) and S.mayCall() then ask() end
end)
vh.on_stop(function() school.halt(); save() end)
