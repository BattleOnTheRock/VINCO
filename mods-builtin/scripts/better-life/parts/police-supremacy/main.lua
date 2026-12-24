-- Police Supremacy: the police do police work. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on. First version, untested in game.
--   traffic         speeding, a crash or a stolen car count only when an officer really sees it. Then you are pulled over instead
--                   of getting a star: stop, wait, the officer comes, checks your papers, looks into the car, warns or fines you.
--                   Drive on and it is a star.
--                   Drunk at the wheel is seen (PED::_GET_PED_DRUNKNESS, from 0.4 the game calls you drunk), and every stop has a
--                   breath test and a look at the seatbelt (Hardcore, event "belt")
--   criminals       people who shoot, fight or steal a car near an officer are dealt with: hands up and cuffs for the unarmed,
--                   gunfire only against somebody who shoots.
--   you             at one or two stars: stand still unarmed near an officer and you are taken in for a fine, without a shot. In testing,
--                   off: with City services it is a scene, a patrol car takes you to the station (events "own_arrest", "own_arrest_state",
--                   "own_arrest_end", "own_arrest_stop"). What came of it, the fine or Prison's question, is decided here all the same
--   other clothes   in testing, off: at one or two stars, out of sight and in other clothes (vh.wears) they no longer know you
--   witnesses       one or two new stars with no officer around are held back: nobody saw it, no stars. Somebody saw it: they
--                   call the police, 12 seconds in which you can stop the call (aim at them, or pay). Only the game's own
--                   star count is read and set (GET_PLAYER_WANTED_LEVEL, CLEAR_, VI_RAISE_); its witness system is left alone.
--   blood           an officer who sees you bloody (Needs, event "body") wants to know more: get out of sight or it is a star
--   the record      every offence with day, place, who saw it and what became of it (record.lua). Small ones are forgotten after 7 days of
--                   the game, middle ones after 20. The same again is dearer. What you don't pay: two reminders, then a warrant, and the
--                   next stop ends in an arrest. Events: "offence" in and out, "record_ask", "record", "record_set", "verdict"
--   the stop        the part Traffic stop does it when it is there ("stop_ask", "stop_state"); otherwise it goes as before
--   on the beat     officers with names who know you again; in testing, off: checkpoints at night, and officers who also chase others (beat.lua)
-- Papers, fines on a bill and points come from the Economy mod when it is on (events "economy", "bill", "points"). Forged ones are
-- seen through in one of four checks: a fine, and "forged_found" {what} takes them away. A mod whose star comes from the police
-- themselves and not from a deed on the street says "police_called" first: then no witness is asked.
-- The record of it is a paper in the phone's Documents (event "docs").
-- Natives: ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY, VEHICLE::IS_VEHICLE_STOLEN, PED::IS_PED_SHOOTING / IS_PED_IN_MELEE_COMBAT /
-- IS_PED_JACKING, TASK::TASK_ARREST_PED, TASK_HANDS_UP, CUFF_PED, TASK_COMBAT_PED, TASK_GO_TO_ENTITY.
-- measuring       a switch, never saved: the mod stops acting and only reads what the game's own police do, and writes it to
--                 VINCOHook.log as "police-measure" lines. Plan: docs/RECHERCHE-2026-12-21-KI-VERHALTEN.md, section 5.

-- The empty hand has two names: the game answers 0x5595784F (read on 2026-12-22), and until then only the other one was known here, so
-- that standing still never counted as giving up.
local UNARMED = {[0x5595784F] = true, [vh.joaat("weapon_unarmed")] = true}
local LIMITS = {{"60 mph / 97 kph", 27.0}, {"75 mph / 120 kph", 33.5}, {"90 mph / 145 kph", 40.3}, {"Never", 9999}}
local FINE = {speed = 150, fast = 400, crash = 250, phone = 200, licence = 300, registered = 100, insured = 150, stolen = 750, wrongway = 200, redlight = 250, pavement = 150, hitped = 500,
              hitcar = 250, drunk = 600, belt = 100, gun = 250, forged = 500, turn = 50}
local POINTS = {speed = 3, fast = 4, crash = 4, phone = 1, wrongway = 2, redlight = 3, pavement = 2, hitped = 6, hitcar = 3, drunk = 6}
local WORD = {speed = "speeding", fast = "speeding by far", crash = "reckless driving", phone = "the phone at the wheel", licence = "no valid licence", wrongway = "driving against the traffic",
              redlight = "running a red light", pavement = "driving on the pavement", hitped = "hitting a person",
              hitcar = "hitting another vehicle", drunk = "driving drunk", belt = "no seatbelt", gun = "a gun without a permit", forged = "forged papers",
              registered = "car not registered", insured = "no insurance", stolen = "stolen car", turn = "turning without an indicator"}
local GRADE = {fast = 2, crash = 2, licence = 2, stolen = 2, hitped = 2, hitcar = 2, drunk = 2, gun = 2, forged = 2}      -- the others are small
local ID = "police-supremacy"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local cfg
local count = vh.store.get("count", {})
for _, k in ipairs({"stops", "fines", "arrests", "killed", "fled", "given", "points"}) do count[k] = tonumber(count[k]) or 0 end

local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function there(e) return e and n("ENTITY::DOES_ENTITY_EXIST", e) end
local function dead(e) return n("ENTITY::IS_ENTITY_DEAD", e) end
local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function dist(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end
local function carOf(p) local v = n("PED::GET_VEHICLE_PED_IS_USING", p, false); return v and v ~= 0 and v or nil end
local function sees(a, b) return n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", a, b, true, false) end
local function drunk()                            -- 0 to 1; read in the game on 2026-12-22
  local ok, v = pcall(n, "PED::_GET_PED_DRUNKNESS", me())
  return ok and type(v) == "number" and v or 0
end
local function wanted() return n("PLAYER::GET_PLAYER_WANTED_LEVEL", me()) or 0 end
local function tally(k, by) count[k] = count[k] + (by or 1); vh.store.set("count", count) end
local function log(text) vh.log("police: " .. text) end

local kind = {}                                   -- model key -> is it a police model
local function isCop(p)
  local key = vh.model_key(p)
  if key == nil then return false end
  if kind[key] == nil then
    local name = string.lower(vh.model_name(key) or "")
    kind[key] = not name:find("dispatch") and (name:find("police") ~= nil or name:find("copsc") ~= nil or name:find("mmcops") ~= nil or
      name:find("tactical") ~= nil or name:find("swat") ~= nil)
  end
  return kind[key]
end
local people, cops = {}, {}                       -- around the player, once a second
local function look()
  people, cops = {}, {}
  for _, p in ipairs(vh.nearby_people(80, 32)) do
    if isCop(p) then cops[#cops + 1] = p else people[#people + 1] = p end
  end
end
local case, stop                                  -- the criminal being dealt with; the traffic stop
local function free(c) return not (case and case.cop == c) and not (stop and stop.cop == c) end
local function officer(target, most, blind, busy) -- the nearest free officer who sees it; busy: one at work counts, too
  local best, bestD
  local at = pos(target)
  for _, c in ipairs(cops) do
    if there(c) and not dead(c) and (busy or free(c)) then
      local d = dist(pos(c), at)
      if d <= most and (not bestD or d < bestD) and (blind or sees(c, target)) then best, bestD = c, d end
    end
  end
  return best, bestD
end
local function backToWork(c, car)
  if not there(c) or dead(c) then return end
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", c, false)
  if car and there(car) then n("TASK::TASK_ENTER_VEHICLE", c, car, 15000, -1, 1.5, 0)
  else n("TASK::TASK_WANDER_STANDARD", c, 10.0, 0) end
end

-- ---------------------------------------------------------------------------------------------------- the record
local function area() return vh.street and S.area() or "the city" end
local function inMission() return vh.has("mission") and vh.mission() == true end
local book                                        -- record.lua; what it has to say:
local function booked(what, e)
  if what == "reminder" then
    local text = "You owe the police $" .. e.sum .. ". " .. (e.no == 1 and "Please pay it." or "This is the last reminder. Tomorrow there is a warrant.")
    vh.emit("mail", {from = ID, sender = "Police", subject = e.no == 1 and "First reminder" or "Second reminder", text = text, app = "phone.docs", path = "d:" .. ID .. "|record"})
    vh.notify("Police: " .. text)
    log("reminder " .. e.no .. ", $" .. e.sum)
  elseif what == "warrant" then
    vh.emit("mail", {from = ID, sender = "Police", subject = "Warrant", text = "You did not pay $" .. e.sum .. ". There is a warrant for you now. Pay, and it is gone. If not, the next traffic stop ends in an arrest.", app = "phone.docs", path = "d:" .. ID .. "|record"})
    vh.note{kind = "alarm", title = "Police", text = "There is a warrant for you. Pay what you owe, or the next stop ends in an arrest"}
    log("warrant, $" .. e.sum)
  elseif what == "probation" then vh.notify("Police: your probation is over")
  elseif what == "gone" then log("forgotten: " .. e.what) end
end
book = load(vh.read_file("record.lua"), "=record")()(vh, ID, {day = S.day, area = area, tell = booked})
if #book.list == 0 and not book.book.imported then      -- the last five of the older versions: {what, sum}
  local old = vh.store.get("record", {})
  for i = type(old) == "table" and #old or 0, 1, -1 do
    local r = old[i]
    if type(r) == "table" and type(r.what) == "string" then book.add{what = r.what, fine = tonumber(r.sum) or 0, seen = "officer", evidence = 70, state = "paid"} end
  end
  if #book.list > 0 then book.book.imported = true; book.save() end
end
-- Something you did: into the record, and told to the others (the court hears it).
local function offend(what, e)
  if inMission() then return nil end              -- what the story makes you do is not held against you
  local x = book.add{what = what, keys = e.keys, grade = e.grade or 1, seen = e.seen or "officer", evidence = e.evidence or 70, who = e.who, fine = e.fine or 0, due = e.due or 0, state = e.state, area = area()}
  vh.emit("offence", {id = x.id, from = ID, what = x.what, grade = x.grade, seen = x.seen, evidence = x.evidence, who = x.who, fine = x.fine, area = x.area, day = x.day})
  S.deed(e.deed or "offence", {seen = x.seen, who = x.who, area = x.area})
  book.say()
  return x
end
vh.on("offence", function(_, v)                   -- another mod saw one
  if type(v) ~= "table" or v.from == ID or type(v.what) ~= "string" or inMission() then return end
  book.add{id = v.id and tostring(v.id) or nil, from = tostring(v.from), what = v.what:sub(1, 90), keys = type(v.key) == "string" and {v.key} or nil, grade = v.grade, seen = v.seen, evidence = v.evidence, who = v.who and tostring(v.who) or nil,
           fine = v.fine, area = type(v.area) == "string" and v.area or nil, day = tonumber(v.day), state = (tonumber(v.grade) or 1) > 1 and "open" or "paid"}
end)
vh.on("record_ask", function() book.say() end)
vh.on("record_set", function(_, v) book.set(v) end)
vh.on("verdict", function(_, v)
  if type(v) ~= "table" then return end
  book.set{id = v.id, state = v.id and "closed" or nil, probation = v.result == "probation" and tonumber(v.days) or nil}
end)

-- ---------------------------------------------------------------------------------------------------- papers and fines
local economy, economyAt = nil, -99999
local billedAt = -99999
local function hasEconomy() return vh.ticks() - economyAt < 10000 end
vh.on("economy", function(_, v)
  economy, economyAt = type(v) == "table" and v or {}, vh.ticks()
  if economy.owe == 0 and vh.ticks() - billedAt > 10000 and book.due() > 0 then      -- all bills are paid, so ours are too
    book.paid()
    if book.book.warrant then book.set{warrant = false}; vh.notify("Police: paid. The warrant is gone") end
  end
end)
local licence, licenceAt = nil, -99999            -- from the part Licence and wallet: what your papers are worth
vh.on("licence", function(_, v) if type(v) == "table" and type(v.kinds) == "table" then licence, licenceAt = v, vh.ticks() end end)
local function hasLicence() return vh.ticks() - licenceAt < 25000 end
-- A forged card says valid where there is none, until closely() below finds it out. It helps nobody who is suspended, whose licence has
-- run out or whose card is lost. Traffic stop and Traffic rules see it the same way.
local function forgedCard()
  return type(licence.forged) == "table" and licence.forged.car == true and licence.kinds.car == "none" and licence.card ~= "lost"
end
local function licensed(p)                        -- allowed: for what you sit in, a boat too
  if hasLicence() then
    local k = ({boat = "boat", car = "car"})[p.kind or "car"] or "pilot"
    return licence.kinds[k] == "valid" or k == "car" and forgedCard()
  end
  if p.allowed ~= nil then return p.allowed end
  return p.licence
end
local function papers() return hasEconomy() and type(economy.papers) == "table" and economy.papers or {licence = true, registered = true, insured = true} end
local function charge(list, who)
  local sum, words, points, grade = 0, {}, 0, 1
  for _, k in ipairs(list) do
    sum, words[#words + 1], points, grade = sum + FINE[k] * book.dearer(k), WORD[k], points + (POINTS[k] or 0), math.max(grade, GRADE[k] or 1)
  end
  sum = math.floor(sum * cfg.fines / 100)
  local text = table.concat(words, ", ")
  if sum < 1 then return 0, text end
  sum = S.cost(sum)
  tally("fines", sum)
  tally("points", points)
  local due = sum
  if points > 0 then
    vh.emit("points", {points = points})
    vh.emit("licence_set", {points = points, why = text})
  end
  if hasEconomy() then
    billedAt = vh.ticks()
    vh.emit("bill", {from = "Police", what = text, amount = sum, kind = "fine"})
  else
    local part = math.floor(math.min(sum, vh.cash() or 0))
    if part > 0 and vh.cash_take(part) then due = sum - part end
  end
  offend(text, {keys = list, grade = grade, who = who, fine = sum, due = due, deed = "traffic"})
  return sum, text, not hasEconomy() and due or 0
end
local function payUpAll()                         -- the row, or the button on the paper
  local due = book.due()
  if due < 1 then return vh.notify("Police: you owe nothing") end
  if hasEconomy() then return vh.notify("Police: your fines are bills. Pay them in the bank app") end
  local part = math.floor(math.min(due, vh.cash() or 0))
  if part < 1 or not vh.cash_take(part) then return vh.notify("Police: you have no money on you") end
  book.paid(part)
  if book.due() > 0 then return vh.notify("Police: $" .. part .. " paid, $" .. book.due() .. " to go") end
  local was = book.book.warrant
  if was then book.set{warrant = false} end
  vh.notify("Police: $" .. part .. " paid" .. (was and ". The warrant is gone" or ". You owe nothing"))
  book.say()
end
local ownStar = -99999                            -- a star of this mod: no witness needed
vh.on("police_called", function() ownStar = vh.ticks() end)
-- With an officer in view the game made three stars of one within a third of a second (measured on 2026-12-22, three times of
-- three; with nobody near it stayed one). So the most possible is held at the number meant for a moment. Untested in game.
local cap                                         -- held now: {level, was, till}
local function capBack()
  if cap and n("PLAYER::GET_MAX_WANTED_LEVEL") == cap.level then n("PLAYER::SET_MAX_WANTED_LEVEL", cap.was) end   -- somebody else set it meanwhile: theirs
  cap = nil
end
local function raise(level)
  capBack()
  local most = n("PLAYER::GET_MAX_WANTED_LEVEL")
  if type(most) == "number" and most > level and wanted() < level then
    cap = {level = level, was = most, till = vh.ticks() + 2500}
    n("PLAYER::SET_MAX_WANTED_LEVEL", level)
  end
  n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", me(), level)
end
local function star(why)
  ownStar = vh.ticks()
  raise(1)
  log("star: " .. why)
end

-- ---------------------------------------------------------------------------------------------------- the traffic stop
local calmUntil = 0                               -- no new stop for a while
local beat                                        -- names, checkpoints, others (beat.lua), once the settings are there
local suspectTill = 0                             -- you turned round before a checkpoint: they look closer
local settle, asScene                             -- further down: what giving up costs
local function endStop(text, quiet)
  if not stop then return end
  if beat and stop.cop and beat.mine(stop.cop) then beat.again(stop.cop) else backToWork(stop.cop, stop.copCar) end
  log("stop over: " .. text)
  if not quiet then vh.notify("Police: " .. text) end
  stop, calmUntil = nil, vh.ticks() + 120000
end
-- The part Traffic stop does the stop when it is there. It has a second to say so; with nobody there it begins at once.
local others                                      -- a stop that Traffic stop does for us: {id, list, cop, who, since, saw}
local answered = false                            -- it has answered before: a mod of its own, without Better Life
local function stopPart() return answered or vh.better and vh.better.running and vh.better.running("traffic-stop") or false end
local asked = 0
local function pullOver(cop, list, why)
  local car = carOf(me())
  if not car then return end
  local now = vh.ticks()
  stop = {cop = cop, copCar = carOf(cop), car = car, list = list, state = "signal", till = now + 35000, still = 0, next = 0, why = why}
  if cop and there(cop) and beat then stop.face, stop.knows = beat.meet(cop) end
  tally("stops")
  log("pull over: " .. why .. (stop.face and ", by officer " .. stop.face.name .. (stop.knows and " who knows you" or "") or ""))
  local fine, grade = 0, 1
  for _, k in ipairs(list) do fine, grade = fine + math.floor(FINE[k] * cfg.fines / 100), math.max(grade, GRADE[k] or 1) end
  asked = asked + 1
  stop.ask = ID .. ":" .. now .. ":" .. asked
  vh.emit("stop_ask", {id = stop.ask, from = ID, what = list[1] and WORD[list[1]] or why, key = list[1], why = why, fine = fine, grade = grade, who = cop and tostring(cop) or nil,
                       officer = stop.face and "Officer " .. stop.face.name or nil})
  if stopPart() then stop.quietTill = now + 1000 else vh.notify("Police: " .. why .. ". Pull over and stop") end
end
local function arrestAt(cop, due)                 -- a warrant, or the stop ended in an arrest
  local owed = not hasEconomy() and book.due() or 0
  local sum = math.floor(due * cfg.fines / 100) + owed
  book.paid()
  book.set{warrant = false}
  S.news("The police arrested a driver at a traffic stop", {kind = "police", area = area()})
  if not asScene(2, sum, cop) then settle(2, sum) end
end
vh.on("stop_state", function(_, v)
  if type(v) ~= "table" or v.id == nil then return end
  if stop and stop.ask == v.id then
    if v.state == "none" then
      if stop.quietTill then stop.quietTill = nil; vh.notify("Police: " .. stop.why .. ". Pull over and stop") end
      return
    end
    if stop.state ~= "signal" then return end     -- too late: ours is under way
    answered = true
    others = {id = v.id, list = stop.list, cop = stop.cop, face = stop.face, since = vh.ticks()}
    stop = nil
    log("the part Traffic stop does it")
  end
  local o = others
  if not o or o.id ~= v.id then return end
  o.since = vh.ticks()
  if v.state ~= "over" then return end
  others, calmUntil = nil, vh.ticks() + 120000
  log("stop over, Traffic stop says: " .. tostring(v.result))
  if (v.result == "ticket" or v.result == "arrest" or v.result == "fled") and o.face then beat.angry(o.face, o.cop) end
  if v.result == "fled" or v.fled then tally("fled") end      -- fled with a ticket: the player wants no star for it there
  if v.result == "fled" then
    vh.after(1500, function()                     -- a star, if it did not see to that itself
      if wanted() == 0 and not inMission() then star("you did not stop") end
    end)
  elseif v.result == "arrest" then
    vh.after(1500, function() if vh.ticks() - (o.taken or -99999) > 5000 and wanted() == 0 and not inMission() then arrestAt(o.cop, 500) end end)
    o.waits = true
    others = o                                    -- until somebody else has you: then it is theirs
    vh.after(2000, function() if others == o then others = nil end end)
  end
end)
for _, e in ipairs({"own_arrest", "prison_offer"}) do vh.on(e, function(_, v) if others and type(v) == "table" and v.from ~= ID then others.taken = vh.ticks() end end) end
local function follow(s)                          -- the officer comes after you: by car if there is one, else on foot
  local at = pos(s.car)
  if s.copCar and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", s.copCar, -1) == s.cop then
    local h = n("ENTITY::GET_ENTITY_HEADING", s.car)
    n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", s.cop, s.copCar, {x = at.x + math.sin(h) * 9, y = at.y - math.cos(h) * 9, z = at.z}, 22.0, 0, 0, 786603, 5.0, 0.0)
  elseif carOf(s.cop) then n("TASK::TASK_LEAVE_ANY_VEHICLE", s.cop, 0, 0)
  else n("TASK::TASK_GO_TO_ENTITY", s.cop, me(), -1, 2.0, 2.0) end
end
local beltOn, beltAt = true, -99999               -- from Hardcore, while you drive with its seatbelt on
vh.on("belt", function(_, v) if type(v) == "table" then beltOn, beltAt = v.on == true, vh.ticks() end end)
local function has(list, what) for _, k in ipairs(list) do if k == what then return true end end return false end
local function result(s)
  local p = s.papers or papers()
  local list = {}
  for _, k in ipairs(s.list) do list[#list + 1] = k end
  if not licensed(p) then list[#list + 1] = "licence" end
  if (p.kind or "car") == "car" then             -- a boat or a plane needs only its own licence
    for _, k in ipairs({"registered", "insured"}) do if not p[k] then list[#list + 1] = k end end
  end
  local function closely(what)                    -- one of four looks at a forged paper finds it out
    if math.random(4) > 1 then return log("forged paper not noticed: " .. what) end
    if not has(list, "forged") then list[#list + 1] = "forged" end
    log("forged paper found: " .. what)
    vh.emit("forged_found", {what = what})
  end
  local fake = {car = p.forged == true and p.licence, gun = p.forged_gun}
  if hasLicence() and type(licence.forged) == "table" then fake = {car = forgedCard(), gun = licence.forged.gun == true and licence.kinds.gun ~= "valid"} end
  if fake.car and (p.kind or "car") == "car" then closely("car") end
  if s.searched and hasLicence() then p = setmetatable({gun = licence.kinds.gun == "valid" or fake.gun == true, forged_gun = fake.gun == true}, {__index = p}) end
  if s.searched and (p.gun == false or p.forged_gun == true) then   -- the search finds a gun: is there a permit, and is it one
    local ok, best = pcall(n, "WEAPON::GET_BEST_PED_WEAPON", me(), false, false)
    local guns = ok and math.type(best) == "integer" and best ~= 0 and not UNARMED[best & 0xFFFFFFFF]
    log("search: best weapon " .. (ok and tostring(best) or "not read") .. (guns and (p.gun and ", a forged permit" or ", no permit") or ""))
    if guns then if p.gun then closely("gun") else list[#list + 1] = "gun" end end
  end
  local glass = drunk() >= 0.2                     -- the breath test
  if glass and not has(list, "drunk") then list[#list + 1] = "drunk" end
  if vh.ticks() - beltAt < 10000 and not beltOn then list[#list + 1] = "belt" end
  local stolen = n("VEHICLE::IS_VEHICLE_STOLEN", s.car)
  if stolen then list[#list + 1] = "stolen" end
  if book.book.warrant then                       -- the stop ends here, whatever else he found
    local cop = s.cop
    vh.notify("Police: there is a warrant for you. You are under arrest")
    endStop("an arrest by warrant", true)
    return arrestAt(cop, 500)
  end
  if #list == 0 then return endStop("everything is in order, drive safely") end
  if #list == 1 and (list[1] == "speed" or list[1] == "crash" or list[1] == "phone" or list[1] == "belt") and math.random(100) <= cfg.warn * (s.knows and 0.5 or 1) then return endStop("a warning this time. " .. WORD[list[1]] .. " costs next time") end
  local sum, text, due = charge(list, s.face and "Officer " .. s.face.name or nil)
  if s.face then beat.angry(s.face, s.cop) end
  if stolen or glass then n("VEHICLE::SET_VEHICLE_ENGINE_ON", s.car, false, true, true) end
  if due and due > 0 then vh.notify("Police: you still owe $" .. due .. ". Pay it in Documents, or it comes back") end
  endStop(text .. (sum > 0 and ", $" .. sum or "") .. (stolen and ". The car stays here" or glass and ". Leave the car here and sober up" or ""))
end
local function tickStop(now)
  local s, ped = stop, me()
  if wanted() > 0 then return endStop("called off, you are wanted", true) end
  if not there(s.car) or dead(ped) then return endStop("called off", true) end
  local copThere = s.cop and there(s.cop) and not dead(s.cop)
  local away = copThere and dist(pos(s.cop), pos(ped)) or 0
  local speed = n("ENTITY::GET_ENTITY_SPEED", s.car)
  local inside = carOf(ped) == s.car
  if inside and hasEconomy() then s.papers = papers() end     -- of this car: he may ask you to step out, or you sit in another one by then
  if s.quietTill then                             -- a second for the part Traffic stop
    if now < s.quietTill then return end
    s.quietTill = nil
    vh.notify("Police: " .. s.why .. ". Pull over and stop")
  end
  if s.state == "signal" then
    s.still = speed < 0.7 and s.still + 1 or 0
    if copThere and now >= s.next then s.next = now + 3000; follow(s) end
    if s.still >= 6 then
      s.state, s.till, s.next = "coming", now + 25000, 0
      vh.notify("Police: stay in the car, an officer is coming")
    elseif now > s.till or away > 200 then
      tally("fled")
      star("you did not stop")
      offend("driving away from a stop", {keys = {"fled"}, grade = 2, who = s.face and "Officer " .. s.face.name or nil, state = "open", deed = "fled"})
      if s.face then beat.angry(s.face, s.cop) end
      endStop("you did not stop")
    end
    return
  end
  if speed > 6 or dist(pos(ped), pos(s.car)) > 25 then
    tally("fled")
    star("left the stop")
    offend("driving away from a stop", {keys = {"fled"}, grade = 2, who = s.face and "Officer " .. s.face.name or nil, state = "open", deed = "fled"})
    if s.face then beat.angry(s.face, s.cop) end
    return endStop("you left before it was over")
  end
  if s.state == "coming" then
    if copThere and now >= s.next then
      s.next = now + 2500
      if carOf(s.cop) then n("TASK::TASK_LEAVE_ANY_VEHICLE", s.cop, 0, 0) else n("TASK::TASK_GO_TO_ENTITY", s.cop, ped, -1, 2.0, 1.5) end
    end
    if away < 4.5 or now > s.till then
      s.state, s.till = "papers", now + 6000
      if copThere then n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", s.cop, ped, 6000, 0.0, 0.0, 0.0) end
      vh.notify("Police: licence, registration and insurance, please")
    end
  elseif s.state == "papers" and now > s.till then
    local p = s.papers or papers()
    if not s.searched and (not licensed(p) or math.random(100) <= cfg.search * (s.knows and 1.5 or 1) or now < suspectTill) then
      s.searched, s.state, s.till = true, "search", now + 8000
      vh.notify("Police: " .. (inside and "step out if you like, " or "") .. "we have a look at the car")
    else result(s) end
  elseif s.state == "search" and now > s.till then result(s) end
end
-- A police uniform (vh.outfit; in testing, off by default): from afar you are one of them. Close by for eight seconds an
-- officer sees through it: a star, and until you wear something else nobody falls for it again.
local uniformOn, blown, closeFor, nextUniform = false, false, 0, 0
local function tickUniform(now, level)
  if now < nextUniform then return end
  nextUniform = now + 1000
  local o = cfg.uniform and vh.outfit and vh.outfit(me()) or nil
  local on = o ~= nil and (o.uniform == "police" or o.uniform == "tactical")
  if not on then uniformOn, blown, closeFor = false, false, 0; return end
  if level > 0 then
    if not blown then log("the uniform helps no more, they are after you") end
    uniformOn, blown, closeFor = false, true, 0
    return
  end
  if blown then return end
  if not uniformOn then uniformOn = true; log("you wear a uniform: " .. o.uniform); vh.notify("Police: from afar you look like one of them. Keep your distance") end
  local c = not carOf(me()) and officer(me(), 5) or nil
  closeFor = c and closeFor + 1 or math.max(0, closeFor - 1)
  if closeFor == 4 and c then vh.notify("Police: an officer looks at your badge. Walk on") end
  if closeFor < 8 then return end
  uniformOn, blown, closeFor = false, true, 0
  star("they saw through the uniform")
  vh.notify("Police: you are no officer. They saw through it")
end
local TRIFLE = {speed = true, phone = true, belt = true, wrongway = true, redlight = true, pavement = true, turn = true}   -- what officers let a colleague do
local lastSpeed, checkedCar, phoneSince = 0, nil, nil
local roadLimit, roadLimitAt = nil, -99999        -- from the Traffic rules part: the limit of this road
local offence, offenceAt = nil, -99999            -- and what else the game counted: wrongway, redlight, pavement, hitped
vh.on("road_limit", function(_, v) if type(v) == "table" and tonumber(v.limit) then roadLimit, roadLimitAt = tonumber(v.limit), vh.ticks() end end)
vh.on("traffic_offence", function(_, v)
  if type(v) == "table" and FINE[v.what] and WORD[v.what] then offence, offenceAt = v.what, vh.ticks() end
end)
local function phoneOut(ped)                      -- -1: put away (seen in the game)
  local ok, state = pcall(n, "_UNNAMED::_0xA0567FFC02A30D36", ped)
  return ok and math.type(state) == "integer" and state >= 0
end
local function watchDriving(now)
  local ped = me()
  local car = carOf(ped)
  local speed = car and n("ENTITY::GET_ENTITY_SPEED", car) or 0
  local before = lastSpeed
  lastSpeed = speed
  if not car or stop or others or now < calmUntil then phoneSince = nil; return end
  if n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) ~= ped then return end
  local limit = now - roadLimitAt < 3000 and roadLimit or LIMITS[cfg.limit][2]
  local what
  if before - speed > 8 and before > 12 then what = "crash" elseif speed > limit * 1.35 then what = "fast" elseif speed > limit then what = "speed"
  elseif now - offenceAt < 2500 then what = offence
  elseif cfg.drunk and speed > 4 and drunk() >= 0.4 then what = "drunk" end
  if cfg.phone and speed > 5 and phoneOut(ped) then
    phoneSince = phoneSince or now
    if not what and now - phoneSince >= 2000 then what = "phone" end
  else phoneSince = nil end
  if what and uniformOn and TRIFLE[what] then return end
  if what then
    local c = officer(ped, 60)
    if c then pullOver(c, {what}, "we saw that: " .. WORD[what]) end
  elseif speed > 3 and checkedCar ~= car and not uniformOn then     -- each car once: does an officer nearby want to see your papers
    local c = officer(ped, 25)
    if not c then return end
    checkedCar = car
    if n("VEHICLE::IS_VEHICLE_STOLEN", car) and math.random(100) <= 60 then pullOver(c, {}, "that car is reported stolen")
    elseif math.random(100) <= cfg.checks + (cfg.checks > 0 and book.book.warrant and 30 or 0) + (now < suspectTill and 50 or 0) then pullOver(c, {}, now < suspectTill and "you turned round before the checkpoint" or "a routine check") end
  end
end

-- ---------------------------------------------------------------------------------------------------- criminals
local arrest = load(vh.read_file("arrest.lua"), "=arrest-police")()(vh, {n = n, log = log, from = "police-supremacy"})   -- what becomes of them
local done = {}                                   -- people already dealt with, by tostring(ped), for five minutes: the game
                                                  -- hands out a new object each time, only its text stays the same
local function endCase(text)
  log("case over: " .. text)
  done[tostring(case.ped)] = vh.ticks()
  local c = case
  case = nil
  if not c.handed then backToWork(c.cop, c.copCar) end
end
local function openCase(p, what, cop)
  case = {ped = p, cop = cop, copCar = carOf(cop), what = what, till = vh.ticks() + 60000, next = 0, state = "chase"}
  log(string.format("%s: an officer deals with it", what))
  if cfg.tell then vh.notify("Police: " .. what .. " nearby, an officer steps in") end
end
local function watchPeople(now)
  if case then return end
  for _, p in ipairs(people) do
    if there(p) and not done[tostring(p)] and not dead(p) then
      local what = n("PED::IS_PED_SHOOTING", p) and "shots fired" or n("PED::IS_PED_JACKING", p) and "a car theft" or n("PED::IS_PED_IN_MELEE_COMBAT", p) and "a fight" or nil
      -- mission people, crew, partner and bodyguards belong to somebody: hands off
      if what and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) then
        local c = officer(p, 50)
        if c and not arrest.has(c) and not arrest.has(p) then return openCase(p, what, c) end
      end
    end
  end
  for h, t in pairs(done) do if now - t > 300000 then done[h] = nil end end
end
local function tickCase(now)
  local c = case
  if not there(c.ped) then return endCase("the suspect is gone") end
  if dead(c.ped) then
    if c.fire then tally("killed") end
    return endCase(c.fire and "the shooter is dead" or "the suspect is dead")
  end
  if not there(c.cop) or dead(c.cop) then return endCase("the officer is down") end
  if now > c.till then return endCase("the suspect got away") end
  local d = dist(pos(c.cop), pos(c.ped))
  if d > 150 then return endCase("the suspect got away") end
  if c.state == "cuffed" then if now > c.release then endCase("arrested") end return end
  if n("PED::IS_PED_SHOOTING", c.ped) then c.fire = now end
  if c.fire and now - c.fire < 15000 then         -- only somebody who shoots is shot at
    if c.state ~= "fire" or now >= c.next then
      c.state, c.next = "fire", now + 8000
      n("TASK::TASK_COMBAT_PED", c.cop, c.ped, 0, 0, 0, 0)
    end
    return
  end
  if c.state == "fire" then c.state, c.next = "chase", 0; n("TASK::CLEAR_PED_TASKS", c.cop, true, false) end
  if c.state == "chase" then
    if now >= c.next then
      c.next = now + 6000
      if carOf(c.cop) then n("TASK::TASK_LEAVE_ANY_VEHICLE", c.cop, 0, 0) else n("TASK::TASK_ARREST_PED", c.cop, c.ped) end
    end
    if d < 12 and not c.asked and not carOf(c.ped) then
      c.asked = true
      n("TASK::CLEAR_PED_TASKS", c.ped, true, false)
      if math.random(100) <= 65 then
        n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", c.ped, true)
        n("TASK::TASK_HANDS_UP", c.ped, 20000, c.cop, -1, 0)
      else n("TASK::TASK_FLEE_PED", c.ped, c.cop, 0, 0) end
    end
    if d < 2.2 and c.asked then
      n("TASK::CUFF_PED", c.ped)
      c.state, c.release = "cuffed", now + 8000
      tally("arrests")
      -- he keeps them until the patrol car has them, or leads them off himself; then he goes back to work
      c.handed = arrest.take(c.ped, {cops = {c.cop}, back = function(cop) backToWork(cop, c.copCar) end})
      if cfg.tell then vh.notify("Police: suspect arrested") end
    end
  end
end

-- ---------------------------------------------------------------------------------------------------- you, at one or two stars
local stillFor, calmed = 0, {}
local offer                                       -- you gave up, and Prison asks what you want: {level, sum, till, scene}
local scene                                       -- your arrest as a scene goes on in City services: {level, sum, home, state, till}
local RIDE = {"whole", "part", "skip"}
local function gaveUp(level, sum, due, state)     -- one entry for it; what brought the stars is settled with it
  for _, e in ipairs(book.list) do if e.state == "open" and e.due == 0 then e.state = "closed"; vh.emit("record_set", {id = e.id, state = "closed"}) end end
  if state then return book.add{what = "gave yourself up", keys = {"gaveup"}, grade = level > 1 and 3 or 2, seen = "officer", evidence = 70, state = state} end
  offend("gave yourself up", {keys = {"gaveup"}, grade = level > 1 and 3 or 2, fine = sum, due = due, deed = "arrest"})
end
local function payUp(level, sum)
  local due = sum
  if sum > 0 then
    tally("fines", sum)
    if hasEconomy() then
      billedAt = vh.ticks()
      vh.emit("bill", {from = "Police", what = "gave yourself up", amount = sum, kind = "fine"})
    else local part = math.floor(math.min(sum, vh.cash() or 0)); if part > 0 and vh.cash_take(part) then due = sum - part end end
    gaveUp(level, sum, due)
  end
  log("gave up at " .. level .. " star(s), fine " .. sum)
  vh.notify("Police: you gave yourself up. Fine: $" .. sum)
end
local function decided(yes)
  local o = offer
  offer = nil
  if yes then gaveUp(o.level, 0, 0, "closed"); log("gave up at " .. o.level .. " star(s), a sentence instead of the fine") else payUp(o.level, o.sum) end
  if o.scene then vh.emit("own_arrest_end", {how = yes and "prison" or "fine"}) end
end
vh.on("prison_answer", function(_, v)             -- a sentence instead of the fine only after your yes
  if offer and type(v) == "table" then decided(v.yes == true) end
end)
-- What it costs you. home: where you gave up, for a sentence that is stopped; place: you stand at the station, and City services waits
function settle(level, sum, home, place)
  if vh.better and vh.better.running("prison") then      -- its question comes; no answer in a minute: the fine
    offer = {level = level, sum = sum, till = vh.ticks() + 60000, scene = place ~= nil}
    return vh.emit("prison_offer", {from = "police-supremacy", fine = sum, home = home})
  end
  payUp(level, sum)
  if place then vh.emit("own_arrest_end", {how = "fine"}) end
end
function asScene(level, sum, cop)           -- false: not wanted, or nobody here has a car
  if not cfg.scene or not vh.better or not vh.better.running("city-services") then return false end
  local ped = me()
  local at = pos(ped)
  for _, c in ipairs(cops) do                     -- one who already arrests you goes on with it, star or no star, and the game's arrest wins
    if there(c) and not dead(c) and not carOf(c) and dist(pos(c), at) < 30 then n("TASK::CLEAR_PED_TASKS", c, false, false) end
  end
  scene = {level = level, sum = sum, state = "asked", till = vh.ticks() + 3000, home = {x = at.x, y = at.y, z = at.z, h = n("ENTITY::GET_ENTITY_HEADING", ped)}}
  vh.emit("own_arrest", {from = "police-supremacy", level = level, fine = sum, ride = RIDE[cfg.ride] or "part", talk = cfg.talk, officer = cop and tostring(cop) or nil})
  return true
end
vh.on("own_arrest_state", function(_, v)          -- it is said again every three seconds: still at it
  local s = scene
  if not s or type(v) ~= "table" then return end
  s.till = vh.ticks() + 10000
  if v.state == s.state then return end
  s.state = v.state
  if v.state == "refused" then
    scene = nil
    log("no scene, the old way: " .. tostring(v.text))
    settle(s.level, s.sum)
  elseif v.state == "station" then
    scene = nil
    settle(s.level, s.sum, s.home, v.place or "street")
  elseif v.state == "over" then
    scene = nil
    log("the scene is over: " .. tostring(v.how) .. ", " .. tostring(v.text))
    if v.how == "broken" then return settle(s.level, s.sum, s.home) end
    if v.how ~= "ran" then return end             -- a mission, a load, death, a switch: that is all
    tally("given", -1)
    ownStar = vh.ticks()
    raise(s.level)
    vh.notify("Police: " .. tostring(v.text) .. ". They are after you again")
  end
end)
local function tickScene(now)                     -- City services says nothing more: it was switched off or broke
  if vh.has("paused") and vh.paused() then scene.till = now + 10000 end
  if now <= scene.till then return end
  local s = scene
  scene = nil
  log("no word from City services in state " .. tostring(s.state) .. ", the old way")
  vh.emit("own_arrest_stop", {})
  settle(s.level, s.sum)
end
local downAt = -99999                             -- the part Bleeding out: you lie on the ground, nobody arrests you there
vh.on("bleeding_out", function(_, v) if type(v) == "table" then downAt = v.down == true and vh.ticks() or -99999 end end)
local lastShot = -99999
local LR, UD = vh.joaat("INPUT_MOVE_LR"), vh.joaat("INPUT_MOVE_UD")
local function walks()                            -- you want to move: a key or the stick
  for _, c in ipairs({LR, UD}) do if math.abs(n("PAD::GET_CONTROL_NORMAL", 0, c) or 0) > 0.25 then return true end end
  return false
end
local function tickSurrender(now, level)
  local ped = me()
  if n("PED::IS_PED_SHOOTING", ped) then lastShot = now end
  local quiet = level <= 2 and UNARMED[vh.weapon(ped)] and not carOf(ped) and now - lastShot > 10000
  if quiet and cfg.measured and level == 1 then   -- unarmed at one star: they arrest, they don't shoot
    for _, c in ipairs(cops) do
      if there(c) and not dead(c) and n("PED::IS_PED_IN_COMBAT", c, ped) and now - (calmed[tostring(c)] or -99999) > 8000 then
        calmed[tostring(c)] = now
        n("TASK::TASK_ARREST_PED", c, ped)
        log("measured: an officer arrests instead of shooting")
      end
    end
  end
  if not cfg.surrender or not quiet or n("PLAYER::IS_PLAYER_BEING_ARRESTED", ped, true) then stillFor = 0; return end
  local cop = officer(ped, 20) or officer(ped, 3, true)         -- right beside you nothing is in between, whatever the look says
  if not cop and case and case.state ~= "cuffed" then           -- the only one near deals with somebody else: you go first (2026-12-23, a fight
    local c = officer(ped, 20, nil, true)                       -- nearby and nobody took you in, until the game arrested you itself)
    if c and c == case.cop then cop = c end
  end
  if not cop then stillFor = 0; return end
  local far, fast = dist(pos(cop), pos(ped)), n("ENTITY::GET_ENTITY_SPEED", ped)
  -- He takes hold of you and pushes you about for seconds, up to 2.8 m/s: that is no running away as long as you press no key to walk.
  if fast > 0.3 and (far >= 3 or walks()) then stillFor = 0; return end
  stillFor = stillFor + 1
  if stillFor == 2 then vh.notify("Police: hands where we can see them. Keep still") end
  -- Close by it takes half as long: the game's own arrest began six to ten seconds after he stood beside you (2026-12-23) and won.
  if stillFor < (far < 8 and 5 or 10) then return end
  stillFor = 0
  if case and case.cop == cop then endCase("you gave yourself up") end
  n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", ped)
  local sum = math.floor((level == 1 and 250 or 750) * cfg.fines / 100)
  tally("given")
  if not asScene(level, sum, cop) then settle(level, sum) end
end

-- Other clothes: they look for what they saw. Two pieces changed where no officer sees it, ten seconds unseen: nobody knows you.
local worn, unseen, nextWorn = nil, 0, 0          -- what they saw you in
local function tickClothes(now, level)
  if not cfg.clothes or level == 0 or level > 2 then worn = nil; return end
  if now < nextWorn then return end
  nextWorn = now + 2000
  local list = vh.wears(me())
  if not list or #list == 0 then return end
  local other = 0
  if worn then for _, item in ipairs(list) do if not worn[item] then other = other + 1 end end end
  if not worn or officer(me(), 60, false, true) then   -- seen: this is what they look for now
    worn, unseen = {}, now
    for _, item in ipairs(list) do worn[item] = true end
    return
  end
  if other < 2 or now - unseen < 10000 then return end
  worn = nil
  n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me())
  log(string.format("other clothes: %d new pieces of %d, unseen for %.0f s, %d star(s) gone", other, #list, (now - unseen) / 1000, level))
  vh.notify("Police: in other clothes nobody knows you any more")
end

-- ---------------------------------------------------------------------------------------------------- witnesses, and blood on you
local held, levelWas, again = nil, 0, {}          -- held: {level, who, mark, till, asked = {}}
local HUSH = 100
local function letGo(text)
  if not held then return end
  if held.mark then vh.marker_remove(held.mark) end
  held = nil
  if text then vh.notify("Police: " .. text) end
end
local function report()                           -- the call went through: the stars come after all
  local level = held.level
  letGo("the call went through, they are coming")
  ownStar = vh.ticks()
  raise(level)
  offend("reported by a witness", {keys = {"witness"}, grade = 2, seen = "witness", evidence = 50, state = "open", deed = "crime"})
  log("witness called: " .. level .. " star(s)")
end
local function witness()                          -- the nearest person with a clear view who was not dealt with yet
  local ped, best, bestD = me(), nil, nil
  local at = pos(ped)
  for _, p in ipairs(people) do
    if there(p) and not dead(p) and not held.asked[tostring(p)] and n("PED::IS_PED_HUMAN", p) and not n("PED::IS_PED_RAGDOLL", p) then
      local d = dist(pos(p), at)
      if d <= 60 and (not bestD or d < bestD) and sees(p, ped) then best, bestD = p, d end
    end
  end
  return best
end
local function nextWitness(now)
  if held.mark then vh.marker_remove(held.mark); held.mark = nil end
  held.who = witness()
  if not held.who then
    count.unseen = (count.unseen or 0) + 1
    vh.store.set("count", count)
    log("nobody saw it, " .. held.level .. " star(s) taken back")
    return letGo(next(held.asked) and "nobody is left who would call" or "nobody saw it")
  end
  held.asked[tostring(held.who)] = true
  held.till = now + 12000
  held.mark = vh.marker_add_for(held.who, "objective")
  if held.mark then vh.marker_colour(held.mark, "red") end
  -- said once for a deed: the first witness who is knocked over or gets away hands on to the next (2026-12-22: four messages in ten
  -- seconds). The line on the screen counts on
  if held.told then log("the next witness is calling") return end
  held.told = true
  vh.note{kind = "alarm", title = "Police", text = "Somebody saw you and is calling them. Aim at them to stop the call"}
end
local function drawCall(now)                      -- every frame while somebody calls: how long you have
  if not held or not held.till then return end
  local left = math.max(0, math.min(12000, held.till - now))
  vh.task_line("witness", {left = "A witness calls the police", mid = math.ceil(left / 1000) .. " s", progress = left / 12000, warn = true})
end
vh.on("made_good", function() if held then letGo("you stayed and helped: nobody calls the police"); log("the call is off, you helped") end end)
local function silence(now, how)                  -- this one says nothing
  local p = held.who
  if there(p) and not dead(p) and not carOf(p) and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) then n("TASK::TASK_FLEE_PED", p, me(), 0, 0) end
  log("witness: " .. how)
  nextWitness(now)
end
local function hush()                             -- the key, or the row: pay them
  if not held or not there(held.who) or dead(held.who) then return vh.notify("Police: nobody is calling the police") end
  if dist(pos(held.who), pos(me())) > 6 then return vh.notify("Police: walk up to the witness first") end
  if not vh.cash_take(HUSH) then return vh.notify("Police: you have no $" .. HUSH .. " on you") end      -- the sum stands in the row: the same in every balance
  vh.emit("expense", {from = ID, what = "a witness", sum = HUSH, kind = "dark"})
  vh.notify("Police: $" .. HUSH .. " and they saw nothing")
  if vh.has("say") then vh.say(held.who, "thanks") end
  silence(vh.ticks(), "paid")
end
local function tickWitness(now, level)
  local was = levelWas
  levelWas = level
  if not cfg.witness then letGo(); return end
  local ped = me()
  if held then
    if level > 0 then                             -- another deed meanwhile: worse, or an officer sees it
      if now - ownStar < 3000 or level > 2 or officer(ped, 80, false, true) then letGo(); return end
      held.level = math.max(held.level, level)
      again[#again + 1] = now
      if #again > 4 and now - again[#again - 4] < 20000 then letGo(); log("the game insists on the stars, left alone"); return end
      n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", ped)
      levelWas = 0
    end
    local p = held.who
    if not there(p) or dead(p) or n("PED::IS_PED_RAGDOLL", p) then return nextWitness(now) end
    if n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", n("PLAYER::GET_PLAYER_INDEX"), p) and dist(pos(p), pos(ped)) < 25 then return silence(now, "threatened") end
    if now >= held.till then return report() end
    return
  end
  if was > 0 or level == 0 or level > 2 or now - ownStar < 3000 then return end
  if #again > 4 and now - again[#again - 4] < 60000 then return end
  if vh.has("mission") and vh.mission() ~= false then return end        -- in a mission, or it can't be told: the game's own way
  look()
  if officer(ped, 80, false, true) or officer(ped, 25, true, true) then return end         -- they saw it, or stand next to it
  held = {level = level, asked = {}}
  again[#again + 1] = now
  if #again > 8 then table.remove(again, 1) end
  n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", ped)
  levelWas = 0
  nextWitness(now)
end
local bloody, bloodyAt, seenBy, bloodCalm = 0, -99999, nil, 0
vh.on("body", function(_, v) if type(v) == "table" then bloody, bloodyAt = tonumber(v.blood) or 0, vh.ticks() end end)
vh.on("custody", function(_, v) if type(v) == "table" and v.on then bloodCalm = math.max(bloodCalm, vh.ticks() + 6000) end end)   -- Prison: they have you already
local function tickBlood(now)
  if not cfg.blood or bloody < 50 or now - bloodyAt > 6000 or now < bloodCalm or uniformOn or carOf(me()) then seenBy = nil; return end
  local c = officer(me(), 14)
  if not seenBy then
    if not c then return end
    seenBy = {since = now}
    vh.notify("Police: an officer stares at the blood on you. Get out of sight, slowly")
  elseif c then
    if now - seenBy.since > 9000 then seenBy, bloodCalm = nil, now + 180000; star("blood on the clothes") end
  elseif not officer(me(), 30) then
    seenBy, bloodCalm = nil, now + 60000
    vh.notify("Police: they lost interest")
  end
end

-- ---------------------------------------------------------------------------------------------------- measuring: reads only
-- The unnamed ones by hash; what they give is shown in this build's code. A read that fails is left out.
local READ = {
  score = "LAW::GET_WANTED_SCORE",
  incident = "_UNNAMED::_0xC6083B9EAAA46238",     -- (ped, slot, also inactive) -> the incident's number, -1 none
  evasion = "MISC::_0x336FF3B161B9577A",          -- (ped, slot, also inactive) -> 0 to 6
  pursuers = "MISC::_0x6CD3654A4EA32D06",         -- (ped) -> officers after that person
  threat = "_UNNAMED::_0xD12B57E626BBC4B2",       -- (ped) -> threat state
  witnesses = "LAW::ARE_WITNESSES_ACTIVE",
  seen = "LAW::_GET_TIME_SINCE_LAST_SEEN_BY_LAW", -- (ped, slot, also inactive) -> seconds
  target = "PED::GET_CURRENT_TARGET_FOR_PED",
  arrested = "TASK::IS_PED_BEING_ARRESTED",
  cuffed = "TASK::IS_PED_CUFFED",
  group = "PED::GET_PED_RELATIONSHIP_GROUP_HASH",
}
local gauge                                       -- the measurement, nil while off
local function note(text) vh.log("police-measure: " .. text) end
local function read(what, ...)
  if gauge.broken[what] then return nil end
  if not gauge.used[what] then                    -- should the game stop here, the last line in the log says at which read
    gauge.used[what] = true
    note("first read: " .. what)
  end
  local ok, value = pcall(vh.native, READ[what], ...)
  if ok then return value end
  gauge.broken[what] = true
  note(what .. " can't be read: " .. tostring(value))
end
local function law(p)                             -- what the game's law keeps about that person
  local incident = read("incident", p, 0, false) or -1
  return {score = read("score", p) or -1, incident = incident, evasion = incident >= 0 and read("evasion", p, 0, false) or -1,
          pursuers = read("pursuers", p) or -1, threat = read("threat", p) or -1,
          seen = incident >= 0 and read("seen", p, 0, false) or -1}
end
local function lawText(l) return string.format("score %d, incident %d, evasion %d, pursuers %d, threat %d, last seen %.0f s", l.score, l.incident, l.evasion, l.pursuers, l.threat, l.seen) end
local function after(p)                           -- how many officers go for that person, and the nearest officer
  local count, near = 0, 999
  local at = pos(p)
  for _, c in ipairs(cops) do
    if there(c) and not dead(c) then
      if n("PED::IS_PED_IN_COMBAT", c, p) or read("target", c) == p then count = count + 1 end
      near = math.min(near, dist(pos(c), at))
    end
  end
  return count, near
end
local function line(key, text, extra)             -- only when it changed, or every ten seconds
  local now, last = vh.ticks(), gauge.lines[key]
  if last and last.text == text and now - last.at < 10000 then return end
  gauge.lines[key] = {text = text, at = now}
  note(key .. ": " .. text .. (extra or ""))
end
local SERVICE = {"police", "sheriff", "swat", "ambul", "medic", "fire", "army", "milit", "barracks", "riot", "fbi", "tank"}
local function meet(e, vehicle)                   -- each kind of person on duty and each service vehicle once
  local key = vh.model_key(e)
  if key == nil or gauge.met[key] then return end
  gauge.met[key] = true
  local name = vh.model_name(key) or "model " .. tostring(key)
  if vehicle then
    for _, part in ipairs(SERVICE) do
      if string.lower(name):find(part, 1, true) then
        gauge.services = gauge.services + 1
        return note("vehicle " .. name .. " at " .. wanted() .. " stars")
      end
    end
  elseif not name:find("^a_") then                -- a_ = passers-by
    local group = read("group", e)
    note(string.format("person %s, group %s, at %d stars", name, math.type(group) == "integer" and string.format("0x%08X", group & 0xFFFFFFFF) or "?", wanted()))
  end
end
local function tickGauge(now)
  local g, ped = gauge, me()
  -- who commits a crime right now (twice a second)
  for _, p in ipairs(people) do
    if there(p) and not dead(p) then
      local what = n("PED::IS_PED_SHOOTING", p) and "shoots" or n("PED::IS_PED_JACKING", p) and "steals a car" or n("PED::IS_PED_IN_MELEE_COMBAT", p) and "fights" or nil
      local key = tostring(p)
      local c = g.crimes[key]
      if what and not c and g.open < 6 then
        g.count, g.open = g.count + 1, g.open + 1
        c = {ped = p, id = "npc " .. g.count, what = what, mission = n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p)}
        g.crimes[key] = c
      end
      if what and c and not c.over then c.what, c.at = what, now end
    end
  end
  if now < g.next then return end
  g.next = now + 1000
  g.seconds = g.seconds + 1
  -- you
  local mine, level = law(ped), wanted()
  local armed = not UNARMED[vh.weapon(ped)]
  local hunters, near = after(ped)
  local held = read("arrested", ped)
  held = held == true or type(held) == "number" and held ~= 0
  if level > 0 then
    local row = level .. (armed and " armed" or " unarmed")
    local r = g.stars[row] or {seconds = 0, combat = 0, arrest = 0}
    g.stars[row] = r
    r.seconds, r.combat, r.arrest = r.seconds + 1, r.combat + (hunters > 0 and 1 or 0), r.arrest + (held and 1 or 0)
  end
  line("you", string.format("%d stars, %s, %s, %s, witnesses %s, officers %d, going for you %d%s", level, armed and "armed" or "unarmed",
    carOf(ped) and "in a car" or n("ENTITY::GET_ENTITY_SPEED", ped) > 0.5 and "moving" or "still", lawText(mine), tostring(read("witnesses", ped)), #cops, hunters, held and ", BEING ARRESTED" or ""),
    string.format(", nearest %.0f m", near))
  -- them, for 30 s after the last deed
  for _, c in pairs(g.crimes) do
    if not c.over then
      if not there(c.ped) then c.over = "gone"
      elseif dead(c.ped) then c.over = "dead"
      elseif now - c.at > 30000 then c.over = "calm" end
      if c.over then
        g.open = g.open - 1
        line(c.id, c.over .. (c.police and ", the police had been after them" or ", no officer cared"))
        if c.over == "dead" and c.police then g.shot = g.shot + 1 end
        c.ped = nil
      else
        local l = law(c.ped)
        local officers, d = after(c.ped)
        local cuffed = read("cuffed", c.ped) == true
        if l.score > 0 and not c.scored then c.scored = true; g.scored = g.scored + 1 end
        if l.incident >= 0 and not c.incident then c.incident = true; g.incidents = g.incidents + 1 end
        if d < 60 and not c.close then c.close = true; g.close = g.close + 1 end
        if officers > 0 and not c.police then c.police = true; g.chased = g.chased + 1 end
        if cuffed and not c.cuffed then c.cuffed = true; g.cuffed = g.cuffed + 1 end
        line(c.id, string.format("%s%s, %s, officers going for them %d%s", c.what, c.mission and " (mission or mod person)" or "", lawText(l), officers, cuffed and ", CUFFED" or ""),
          string.format(", nearest officer %.0f m", d))
      end
    end
  end
  -- one order given with the test row: does it hold
  local o = g.order
  if o then
    if now > o.till or not there(o.cop) or not there(o.ped) then
      g.order = nil
      note("order: over")
    else
      local cuffed = read("cuffed", o.ped) == true
      line("order", string.format("officer on foot %s, in combat with you %s, suspect cuffed %s, target is the suspect %s", tostring(carOf(o.cop) == nil),
        tostring(n("PED::IS_PED_IN_COMBAT", o.cop, ped)), tostring(cuffed), tostring(read("target", o.cop) == o.ped)), string.format(", %.0f m apart", dist(pos(o.cop), pos(o.ped))))
    end
  end
  if g.seconds % 3 == 0 then
    for _, p in ipairs(vh.nearby_people(120, 48)) do meet(p) end
    if vh.nearby_vehicles then for _, v in ipairs(vh.nearby_vehicles(120, 32)) do meet(v, true) end end
  end
end
local function verdict()                          -- the answer so far, in a few words
  local g = gauge
  if not g then return "not measuring" end
  if g.close == 0 then return "no crime near an officer yet" end
  return string.format("officers went after %d of %d", g.chased, g.close)
end
local function measure(on)
  if on == (gauge ~= nil) then return end
  if on then
    gauge = {broken = {}, used = {}, lines = {}, met = {}, crimes = {}, stars = {}, count = 0, open = 0, close = 0, scored = 0, incidents = 0, chased = 0,
             cuffed = 0, shot = 0, services = 0, seconds = 0, next = 0}
    note("on. The mod itself does nothing now")
    return vh.notify("Police: measuring. The mod only watches until you switch it off")
  end
  local g = gauge
  note(string.format("RESULT after %d s: %d people committed a crime, %d near an officer, %d with a score, %d with an incident, %d with officers after them, %d cuffed, %d shot",
    g.seconds, g.count, g.close, g.scored, g.incidents, g.chased, g.cuffed, g.shot))
  local rows = {}
  for row in pairs(g.stars) do rows[#rows + 1] = row end
  table.sort(rows)
  for _, row in ipairs(rows) do
    local r = g.stars[row]
    note(string.format("RESULT you at %s: %d s, officers fighting you %d s, arresting you %d s", row, r.seconds, r.combat, r.arrest))
  end
  gauge = nil
  vh.notify("Police: measured. The result is in VINCOHook.log")
end

-- ---------------------------------------------------------------------------------------------------- the clock
local nextTick, nextLook, nextSay = 0, 0, 0
vh.on_frame(function()
  local now = vh.ticks()
  drawCall(now)
  if cap and now >= cap.till then capBack() end
  if now < nextTick then return end
  nextTick = now + 500
  if now >= nextSay then nextSay = now + 5000; vh.emit("police_supremacy", {}); book.say() end   -- others leave fines to this mod
  if others and now - others.since > 180000 then others = nil; log("Traffic stop says nothing more") end
  if offer and now > offer.till then decided(false) end
  if scene then tickScene(now) end
  if scene or offer then bloodCalm = math.max(bloodCalm, now + 6000) end      -- they have you already
  local ped = me()
  if gauge and ped and not dead(ped) and not n("CAM::IS_SCREEN_FADED_OUT") then   -- also in missions: it only reads
    if now >= nextLook then nextLook = now + 1000; look() end
    if scene then vh.emit("own_arrest_stop", {}) end
    letGo()
    levelWas = wanted()
    if stop then endStop("called off, measuring", true) end
    if case then endCase("called off, measuring") end
    arrest.stop("called off, measuring")
    return tickGauge(now)
  end
  if not ped or dead(ped) or n("CAM::IS_SCREEN_FADED_OUT") then
    letGo()
    if stop then endStop("called off", true) end
    if case then endCase("called off") end
    arrest.stop()
    return
  end
  if vh.has("mission") and vh.mission() == true and not cfg.missions then
    letGo()
    levelWas = wanted()
    if stop then endStop("called off, a mission runs", true) end
    if case then endCase("a mission runs") end
    return
  end
  if now >= nextLook then nextLook = now + 1000; look() end
  if scene then                                   -- nothing else of the police for you meanwhile
    letGo()
    levelWas, stillFor = wanted(), 0
    if stop then endStop("called off", true) end
    if case then tickCase(now) end
    return
  end
  if now - downAt < 3000 then                     -- you are down: the ambulance comes first
    letGo()
    levelWas, stillFor = wanted(), 0
    if stop then endStop("called off", true) end
    if case then tickCase(now) end
    return
  end
  tickWitness(now, wanted())
  local level = wanted()
  tickUniform(now, level)
  level = wanted()
  if level == 0 then tickBlood(now) else seenBy = nil end
  if stop then tickStop(now) elseif level == 0 and cfg.traffic then watchDriving(now) end
  if case then tickCase(now) elseif level == 0 and cfg.crime then watchPeople(now) end
  tickClothes(now, level)
  if level > 0 then tickSurrender(now, level) else stillFor = 0 end
end)
vh.on("docs_ask", function()                      -- the record, as a paper on the phone
  local today = S.day()
  local items = {{kind = "card", text = "Police record", sub = "What the officers wrote down", right = count.fines > 0 and "fined" or "clean", tone = count.fines > 0 and "warn" or "good",
    fields = {{"Traffic stops", tostring(count.stops)}, {"Drove on", tostring(count.fled)}, {"Gave yourself up", tostring(count.given)}, {"Fines in all", "$" .. count.fines}, {"Points in all", tostring(count.points)}}},
    {kind = "text", text = "Only what an officer or a witness saw is in here. The points that count now are on your driving licence."}}
  for i, e in ipairs(book.list) do
    if i > 12 then break end
    if i == 1 then items[#items + 1] = {kind = "section", text = "The last ones"} end
    local ago = today - e.day
    local text = e.what:sub(1, 70):gsub("^%l", string.upper)
    items[#items + 1] = {text = text, sub = e.area .. ", " .. (ago < 1 and "today" or ago == 1 and "yesterday" or ago .. " days ago"),
      right = e.state == "court" and "in court" or e.state == "closed" and "closed" or e.due > 0 and "$" .. e.due .. " open" or "$" .. e.fine, tone = (e.due > 0 or e.state == "court") and "warn" or "quiet"}
  end
  local due = book.due()
  if book.book.warrant then items[#items + 1] = {kind = "text", text = "There is a warrant for you. Pay what you owe and it is gone. If not, the next stop ends in an arrest."} end
  if book.probation() then items[#items + 1] = {kind = "text", text = "You are on probation. Days left: " .. book.probation()} end
  if due > 0 then items[#items + 1] = {kind = "button", text = "Pay what you owe", right = "$" .. due, act = "pay", why = hasEconomy() and "Your fines are bills: pay them in the bank app" or nil} end
  vh.emit("docs", {from = "police-supremacy", list = {{id = "record", group = "Police", name = "Police record", sub = count.fines > 0 and "$" .. count.fines .. " in fines" or "Nothing against you", tone = count.fines > 0 and "warn" or "good", items = items}}})
end)
vh.on("doc_do", function(_, v) if type(v) == "table" and v.from == ID and v.act == "pay" then payUpAll() end end)
vh.on("player_spawned", function() others, suspectTill = nil, 0; if beat then beat.reset() end; letGo(); levelWas, seenBy, worn = 0, nil, nil; stop, case, lastSpeed, checkedCar = nil, nil, 0, nil; offer, scene = nil, nil; arrest.stop("the game was loaded") end)
vh.on_stop(function()
  measure(false)
  if held then report() end                       -- switched off during a call: the game gets its stars back
  capBack()
  if stop then backToWork(stop.cop, stop.copCar) end
  if case and not case.handed then backToWork(case.cop, case.copCar) end
  arrest.stop()
  if beat then beat.stop("switched off") end
  if scene or offer and offer.scene then vh.emit("own_arrest_stop", {}) end
  offer, scene = nil, nil
end)

-- ---------------------------------------------------------------------------------------------------- page
local page = vh.page("Police Supremacy")
page:section("Now")
page:status("Officers near you", function() return #cops end)
page:status("Traffic stop", function()
  return stop and ({signal = "pull over and stop", coming = "an officer is coming", papers = "your papers are checked", search = "the car is searched"})[stop.state] or "none"
end)
page:status("Criminal", function() return case and case.what .. (case.state == "cuffed" and ", arrested" or case.state == "fire" and ", shoots" or "") or "none" end)
page:status("Last arrest", arrest.text)
page:help("With City services (and experimental spawning) a patrol car fetches them. Otherwise the officer leads them away on foot. In testing.")
page:status("Witness", function() return held and string.format("calls in %d s, %d stars", math.max(0, math.ceil((held.till - vh.ticks()) / 1000)), held.level) or "none" end)
page:action("Pay the witness ($100)", hush)
page:help("Stand next to the person with the red marker. The call is off, unless somebody else saw it too.")
page:status("Your uniform", function() return not cfg.uniform and "not used" or uniformOn and "fools them from afar" or blown and "they saw through it" or "none" end)
page:section("Your record")
page:status("Entries", function() return #book.list == 0 and "none" or #book.list .. ", " .. book.open() .. " open" end)
page:status("You owe the police", function() return "$" .. book.due() end)
page:status("Warrant", function() return book.book.warrant and "yes: the next stop ends in an arrest" or "no" end)
page:status("On probation", function() local d = book.probation() return d and d .. " days left" or "no" end)
page:action("Pay what you owe", payUpAll)
page:help("Small entries are forgotten after seven days of the game, middle ones after twenty. The same thing again costs a quarter more each time. Unpaid: two reminders, a day apart, then a warrant.")
page:status("Officers who know you", function() return beat and beat.names() or 0 end)
page:section("So far")
page:status("Your stops", function() return count.stops .. ", drove on " .. count.fled .. " times" end)
page:status("Your fines", function() return "$" .. count.fines end)
page:status("Deeds nobody saw", function() return count.unseen or 0 end)
local lastRow = page:status("Criminals", function() return count.arrests .. " arrested, " .. count.killed .. " shot" end)
local limits = {}
for i, l in ipairs(LIMITS) do limits[i] = l[1] end
local LIST = {
  {id = "traffic", label = "Traffic stops", section = "Traffic", default = true, help = "Only what an officer sees counts. Without this mod the game hardly cares how you drive."},
  {id = "limit", label = "Speeding from", options = limits, default = 2, help = "Where Traffic rules is off or the road has no limit of its own: with it on, the limit of each road counts."},
  {id = "phone", label = "No phone at the wheel", default = true, help = "In your hand for two seconds while you drive, and an officer sees it: $200 and a point."},
  {id = "drunk", label = "No alcohol at the wheel", default = true, help = "An officer who sees you drive drunk stops you: $600 and six points, and the car stays. Every other stop has a breath test too."},
  {id = "checks", label = "Routine checks", min = 0, max = 50, step = 5, default = 10, unit = "%", help = "The chance that an officer you pass wants to see your papers, once for each car."},
  {id = "warn", label = "Just a warning", min = 0, max = 100, step = 10, default = 30, unit = "%"},
  {id = "search", label = "Search of the car", min = 0, max = 100, step = 10, default = 30, unit = "%", help = "Always without a licence. So far only a stolen car can be found."},
  {id = "fines", label = "Fines", min = 0, max = 300, step = 25, default = 100, unit = "%", help = "With Economy & money balancer they become bills, and points go on your licence."},
  {id = "crime", label = "Police deal with criminals", section = "Police work", default = true, help = "Fights, car thefts and shootings among people near an officer."},
  {id = "tell", label = "Messages about it", default = true},
  {id = "witness", label = "No witness, no stars", section = "What people see", default = true, help = "One or two stars, no officer near: only a person with a clear view of you calls the police, after 12 seconds. Aim at them or pay them and they don't. Not in missions."},
  {id = "blood", label = "Blood makes officers curious", default = true, help = "With the Needs mod: an officer close by who sees blood on you for nine seconds comes after you."},
  {id = "surrender", label = "Stand still to give up", section = "When they are after you", default = true, help = "One or two stars, unarmed, on foot, still for three to five seconds near an officer: a fine instead of a fight. With the part Prison on you are asked: the fine or a short sentence. In testing."},
  {id = "scene", label = "Arrest as a scene", default = false, help = "In testing. You give up, an officer cuffs you, and a patrol car takes you to the police station of Hamlet. The fine or Prison's question comes there. Run, shoot or get out, and the stars are back. Needs the part City services and SETTINGS > Labs > experimental spawning; without a road, in a building or in a mission it is as before."},
  {id = "ride", label = "The ride to the station", options = {"The whole way", "A short part", "Skip it"}, default = 2, help = "A short part is 40 seconds of it, then the picture goes dark and you are there. One key skips the rest at any time."},
  {id = "talk", label = "The officer talks", default = true, help = "A few words when you are cuffed, at the car and on the way."},
  {id = "measured", label = "No shots at the unarmed", default = false, help = "At one star officers are told to arrest you instead of shooting. An experiment: the game may tell them otherwise again."},
  {id = "clothes", label = "Other clothes shake them off", default = false, help = "In testing. One or two stars, no officer sees you for ten seconds, and you changed at least two pieces: they no longer know you. An officer who sees the new clothes looks for those."},
  {id = "uniform", label = "A police uniform fools them", default = false, help = "In testing. In a police or tactical uniform (ME, Uniforms) there are no routine checks, no stops for trifles, and blood does not bother them. Stand within five metres of an officer for eight seconds and they see through it: one star, until you change."},
  {id = "missions", label = "Also in missions", default = false},
  {id = "checkpoint", label = "Checkpoints at night", section = "On the beat", default = false, help = "In testing. Between 10 pm and 5 am two officers sometimes stand at the road ahead, with lamps you see from afar. Everybody is checked. Turn round before it and they look closer at you. Needs SETTINGS > Labs > experimental spawning."},
  {id = "others", label = "They also chase others", default = false, help = "In testing. An officer in a car goes after somebody else who drives much too fast, and stops them. When the game does not play along three times, it stops trying."},
}
cfg = page:settings(LIST)
-- Hardcore's rule book, event "rules" {step = 1 to 4, parts}: one step for all strict parts. It sets the rows as you would.
local rowOf = {}                                 -- setting -> its row: the settings follow each other, each heading is a row of its own
for _, e in ipairs(LIST) do if lastRow then lastRow = lastRow + (e.section and 2 or 1); rowOf[e.id] = lastRow end end
local RULES = {{checks = 5, warn = 100, fines = 75}, {checks = 10, warn = 60, fines = 100}, {checks = 20, warn = 30, fines = 150}, {checks = 30, warn = 10, fines = 200}}
vh.on("rules", function(_, v)
  local step = type(v) == "table" and math.tointeger(v.step)
  if not step or not RULES[step] or type(v.parts) == "table" and v.parts[ID] == false then return end
  for id, value in pairs(RULES[step]) do
    cfg[id] = value
    vh.store.set("cfg." .. id, value)
    if rowOf[id] then page:set(rowOf[id], value) end
  end
  log(string.format("rule book, step %d: checks %d %%, a warning %d %%, fines %d %%", step, cfg.checks, cfg.warn, cfg.fines))
end)
beat = load(vh.read_file("beat.lua"), "=beat")()(vh, {n = n, there = there, dead = dead, pos = pos, dist = dist, carOf = carOf, sees = sees, isCop = isCop, cfg = cfg, area = area, id = ID, log = log, free = free,
  cops = function() return cops end, limit = function() return vh.ticks() - roadLimitAt < 3000 and roadLimit or nil end,
  busy = function() return stop ~= nil or others ~= nil or scene ~= nil or offer ~= nil or gauge ~= nil or wanted() > 0 end,
  pull = function(cop, why) pullOver(cop, {}, why) end, suspect = function(ms) suspectTill, checkedCar, calmUntil = vh.ticks() + ms, nil, 0 end}, S)
vh.every(1000, function()                         -- the day of the record, and the beat
  if gauge or not me() or vh.paused() then return end
  if not inMission() then book.tick(not hasEconomy() or economy.late == true) end
  beat.tick(vh.ticks())
end)
page:section("Measure the game's own police")
page:toggle("Measure (the mod only watches)", false, function(on) measure(on) end)
page:help("Reads what the police, medics and people do by themselves and writes it to VINCOHook.log. Nothing is changed. Off after a restart.")
page:status("Running", function() return gauge and string.format("%d:%02d min", gauge.seconds // 60, gauge.seconds % 60) or "off" end)
page:status("Crimes among people", function() return gauge and gauge.count .. ", " .. gauge.close .. " near an officer" or "-" end)
page:status("Do officers step in", verdict)
page:status("Service vehicles seen", function() return gauge and tostring(gauge.services) or "-" end)
page:action("Test: one arrest order", function()
  if not gauge then return vh.notify("Police: switch Measure on first") end
  look()
  for _, p in ipairs(people) do
    local c = not dead(p) and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) and officer(p, 80, true)
    if c then
      gauge.order = {cop = c, ped = p, till = vh.ticks() + 20000}
      if carOf(c) then n("TASK::TASK_LEAVE_ANY_VEHICLE", c, 0, 0) end
      n("TASK::TASK_ARREST_PED", c, p)
      note("order: one TASK_ARREST_PED given, at " .. wanted() .. " stars")
      return vh.notify("Police: the order is given, watch the officer for 20 s")
    end
  end
  vh.notify("Police: no officer or nobody near you")
end)
page:help("The only row here that acts: an officer near you is told once to arrest the nearest person. Does the game let it stand?")
page:section("Keys")
page:key("hush", "Pay the witness", nil, hush)
page:section("Try it")
page:action("Test: pull me over now", function()
  if stop or not carOf(me()) then return vh.notify("Police: sit in a car first") end
  look()
  pullOver((officer(me(), 80, true)), {"speed"}, "a test stop")
end)
page:help("Without an officer nearby the check runs by itself.")
page:action("Test: a checkpoint ahead", function()
  local ok, why = beat.build(true)
  vh.notify(ok and "Police: a checkpoint is put up ahead of you" or "Police: no checkpoint: " .. why)
end)
page:help("On a road, in a car. Needs SETTINGS > Labs > experimental spawning.")
page:action("Wipe the record", function() book.clear(); book.say(); vh.notify("Police: the record is empty") end)
page:action("Test: the nearest person is a criminal", function()
  if case then return vh.notify("Police: one case at a time") end
  look()
  for _, p in ipairs(people) do
    local c = not dead(p) and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) and officer(p, 80, true)
    if c then return openCase(p, "a test", c) end
  end
  vh.notify("Police: no officer or nobody near you")
end)
