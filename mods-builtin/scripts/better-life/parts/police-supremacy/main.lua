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
--                   Then the police need their time to arrive (call.lua), and within six metres you can talk to the witness as well
--   blood           an officer who sees you bloody (Needs, event "body") wants to know more: get out of sight or it is a star
--   the record      every offence with day, place, who saw it and what became of it (record.lua). Small ones are forgotten after 7 days of
--                   the game, middle ones after 20. The same again is dearer. What you don't pay: two reminders, then a warrant, and the
--                   next stop ends in an arrest. Events: "offence" in and out, "record_ask", "record", "record_set", "verdict"
--   the register    what follows from it (register.lua): notes, record and convictions, the days they have left, the ways out, and the
--                   one place that says whether you may do something. One pursuit is one matter with its worst charge. Somebody else began
--                   and you stay: a note. More checks and searches with an open matter or a conviction. In testing
--   the stop        the part Traffic stop does it when it is there ("stop_ask", "stop_state"); otherwise it goes as before
--   who hits you    is arrested when an officer sees it, and your fists in return are no deed (defence.lua)
--   the detective   a middle or severe matter that is open brings a detective the next day, who asks (detective.lua). In testing
--   what they know  your face, clothes, car, a camera: remembered without stars, and what they do with it (known.lua). In testing
--   at gunpoint       out of the car, gun away, stand still: an officer says it step by step (gunpoint.lua). In testing
--   you in cuffs      the officer asks what happened while the car is on its way (incuffs.lua). In testing
--   you as a witness  an officer asks what you saw of a fight, a theft or a crash (eyewitness.lua). In testing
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
local me do                                       -- asked once a moment, however many of the functions below want to know it in one look
  local ped, at = nil, -1
  function me() local t = vh.ticks() if t ~= at then ped, at = n("PLAYER::PLAYER_PED_ID"), t end return ped end
end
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
-- The numbers of the police record belong to the one who is played: Lucia's paper does not show Jason's fines. What the officers did among
-- other people (arrested, shot) is the city's. What both shared before goes to the first of them (count.moved), as their record did.
-- Nothing is written before something is counted: mine.move says that count.moved is not in the store yet.
local mine = {keys = {"stops", "fines", "fled", "given", "points", "unseen"}}      -- .of: whose the numbers are now, "jason", "lucia" or "you"
for _, k in ipairs(mine.keys) do mine[k] = true end
local function tally(k, by)
  if k then count[k] = (count[k] or 0) + (by or 1) end
  if not (mine.of and mine[k]) or mine.move then vh.store.set("count", count) end
  if mine.of and (mine[k] or mine.move) then
    local own = {}
    for _, key in ipairs(mine.keys) do own[key] = count[key] end
    vh.store.set("count_" .. mine.of, own)
  end
  mine.move = nil
end
local function countFor(who)                      -- somebody else is played: their numbers
  if not who or who == mine.of then return end
  if mine.move then tally() end                   -- the first one's were not written yet
  mine.of = who
  local own = vh.store.get("count_" .. who, nil)
  if type(own) ~= "table" then
    own = {}
    if not count.moved then for _, k in ipairs(mine.keys) do own[k] = count[k] end count.moved, mine.move = who, true end
  end
  for _, k in ipairs(mine.keys) do count[k] = tonumber(own[k]) or 0 end
end
local function log(text) vh.log("police: " .. text) end

local isCop = load(vh.read_file("police.lua"), "=police")()(vh)      -- by the model and by the group COP
local people, cops = {}, {}                       -- around the player, once a second
local function look()
  people, cops = {}, {}
  for _, p in ipairs(vh.nearby_people(80, 32)) do
    if isCop(p) then cops[#cops + 1] = p else people[#people + 1] = p end
  end
end
local defence, watched = nil, {}                  -- defence.lua; what tickDeeds knows of each person around: tostring(ped) -> {...}
local case, stop                                  -- the criminal being dealt with; the traffic stop
local function free(c) return not (case and case.cop == c) and not (stop and (stop.cop == c or stop.second == c)) end
local held                                        -- a witness is calling (further down)
local function officer(target, most, blind, busy, skip) -- the nearest free officer who sees it; busy: one at work counts, too; skip: says who is not meant
  local best, bestD
  local at = pos(target)
  for _, c in ipairs(cops) do
    if there(c) and not dead(c) and (busy or free(c)) and not (skip and skip(c)) then
      local d = dist(pos(c), at)
      if d <= most and (not bestD or d < bestD) and (blind or sees(c, target)) then best, bestD = c, d end
    end
  end
  return best, bestD
end
-- Who of the police could see you: by the name of the model, or by the game's own group, which some officers in patrol cars have without such a
-- name (police.lua asks both; guards of a prison are of that group as well and are only counted here, as somebody who may see you).
-- count, unnamed: how many, and how many only by the group; near: metres to the nearest; clear: to the nearest with a clear line
local COP = vh.joaat("COP") & 0xFFFFFFFF
local function watching(target)
  local out, at = {count = 0, unnamed = 0}, pos(target)
  local function one(p, unnamed)
    if not there(p) or dead(p) then return end
    local d = dist(pos(p), at)
    out.count = out.count + 1
    if unnamed then out.unnamed = out.unnamed + 1 end
    if not out.near or d < out.near then out.near = d end
    if (not out.clear or d < out.clear) and sees(p, target) then out.clear = d end
  end
  for _, c in ipairs(cops) do one(c) end
  for _, p in ipairs(people) do
    local group = there(p) and n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", p)
    if type(group) == "number" and group & 0xFFFFFFFF == COP then one(p, true) end
  end
  return out
end
local function backToWork(c, car)
  if not there(c) or dead(c) then return end
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", c, false)
  if car and there(car) then n("TASK::TASK_ENTER_VEHICLE", c, car, 15000, -1, 1.5, 0)
  else n("TASK::TASK_WANDER_STANDARD", c, 10.0, 0) end
end

-- ---------------------------------------------------------------------------------------------------- the record
local function whoPlays()                         -- "jason", "lucia" or "you"; nil while nobody is there
  local ped = me()
  if not ped or ped == 0 then return nil end
  local name = tostring(vh.model_name(vh.model_key(ped) or 0) or ""):lower()
  return name:find("lucia", 1, true) and "lucia" or name:find("jason", 1, true) and "jason" or "you"
end
local function area() return vh.street and S.area() or "the city" end
local function inMission() return vh.has("mission") and vh.mission() == true end
local book                                        -- record.lua; what it has to say:
local reg                                         -- register.lua, on top of it
local regPage                                     -- its page in the menu
local beat                                        -- names, checkpoints, others (beat.lua), once the settings are there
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
  elseif what == "gone" then log("forgotten: " .. e.what); if reg then reg.changed(e.id, e.what, "record", "gone", "its time is over") end
  elseif what == "clean" then if reg then reg.ended(e) end end
end
book = load(vh.read_file("record.lua"), "=record")()(vh, ID, {day = S.day, area = area, tell = booked, who = whoPlays, factor = function() return reg and reg.factor() or not reg and 1 or nil end,
  added = function(e) if reg then reg.written(e) end if book.fresh then book.fresh(e) end end, guilty = function(c) if reg then reg.guilty(c) end end})
if #book.list == 0 and not book.book.imported then      -- the last five of the older versions: {what, sum}
  local old = vh.store.get("record", {})
  for i = type(old) == "table" and #old or 0, 1, -1 do
    local r = old[i]
    if type(r) == "table" and type(r.what) == "string" then book.add{what = r.what, fine = tonumber(r.sum) or 0, seen = "officer", evidence = 70, state = "paid"} end
  end
  if #book.list > 0 then book.book.imported = true; book.save() end
end
-- One pursuit: what was written down while you had stars, or in the half minute before the first one, belongs to it.
local fresh, chaseFrom, chaseSeen = {}, nil, -99999        -- fresh: id -> when it was written down
local function oneMatter(ids)                     -- what went into the worst one is settled with it
  local top, gone = book.merge(ids)
  for _, id in ipairs(gone) do vh.emit("record_set", {id = id, state = "closed"}) end
  if #gone > 0 then
    vh.emit("offence", {id = top.id, from = ID, what = top.what, grade = top.grade, seen = top.seen, evidence = top.evidence, fine = top.fine, area = top.area, day = top.day, violent = book.violent(top) or nil, gun = top.gun, own = top.own})
    log("one pursuit, one matter: " .. top.what .. ", and " .. #gone .. " more in it")
  end
  return top
end
local function ofChase() local ids = {} for id, at in pairs(fresh) do if chaseFrom and at >= chaseFrom - 30000 then ids[id] = true end end return ids end
local aft                                         -- after.lua, loaded below
local function pursuit(now, level)                -- told the stars every tick
  if level > 0 then chaseFrom, chaseSeen = chaseFrom or now, now
  elseif chaseFrom and now - chaseSeen > 5000 then aft.last = {ids = ofChase(), at = now}; oneMatter(aft.last.ids); chaseFrom = nil end
  for id, at in pairs(fresh) do if now - at > 30000 and (not chaseFrom or at < chaseFrom - 30000) then fresh[id] = nil end end
end
local function ofThis()                           -- the matters of the pursuit that ends now
  local ids, now = {}, vh.ticks()
  for id, at in pairs(fresh) do if at >= (chaseFrom or now) - 30000 then ids[id] = true end end
  return ids
end
aft = load(vh.read_file("after.lua"), "=after")()(vh, {n = n, log = log, me = me, carOf = carOf, dead = dead, inMission = inMission, wanted = wanted, ofThis = ofThis, ofChase = ofChase,
  back = backToWork, cops = function(ped, most)   -- the officers of the street near you, nobody else's
    local out, at = {}, pos(ped)
    local function one(c) if there(c) and not dead(c) and dist(pos(c), at) <= most and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", c) then out[#out + 1] = c end end
    for _, c in ipairs(cops) do one(c) end
    for _, p in ipairs(people) do if aft.group(p) then one(p) end end      -- five of seven had no name of a policeman (2026-12-29)
    return out
  end,
  cfg = function() return cfg end, chasing = function() return chaseFrom ~= nil end})
local function noGun(days, why) vh.emit("licence_set", {suspend = days, kind = "gun", why = why}) end      -- the gun permit is withdrawn
-- Is somebody else played now? Whoever notices it first, the beat or an event, clears away what belonged to the first one (aft.turned, below).
function aft.turn()
  local other = book.turn()
  countFor(book.who())
  if not other then return false end
  if aft.turned then aft.turned() end
  return true
end
-- Something you did: into the record, and told to the others (the court hears it).
local function offend(what, e)
  if inMission() then return nil end              -- what the story makes you do is not held against you
  aft.turn()
  local x = book.add{what = what, keys = e.keys, grade = e.grade or 1, seen = e.seen or "officer", evidence = e.evidence or 70, who = e.who, fine = e.fine or 0, due = e.due, state = e.state, area = e.at and S.area(e.at) or area(), worst = e.worst, gun = e.gun, own = e.own}
  fresh[x.id] = vh.ticks()
  vh.emit("offence", {id = x.id, from = ID, what = x.what, grade = x.grade, seen = x.seen, evidence = x.evidence, who = x.who, fine = x.fine, area = x.area, day = x.day, violent = book.violent(x) or nil, worst = x.worst, gun = x.gun, own = x.own, settled = e.settled, due = e.due})
  if not e.own then S.deed(e.deed or "offence", {seen = x.seen, who = x.who, area = x.area, at = e.at}) end      -- they began: that is nobody's bad name
  book.say()
  return x
end
local collect                                     -- below: the fine of a small matter that another part saw
vh.on("offence", function(_, v)                   -- another mod saw one
  if type(v) ~= "table" or v.from == ID or type(v.what) ~= "string" or inMission() then return end
  aft.turn()
  local old, due = v.id ~= nil and book.find(tostring(v.id)) ~= nil, tonumber(v.due)      -- due: whoever sent it has asked for the money already, and this is still open
  local grade = tonumber(v.grade) or 1
  local x = book.add{masked = v.masked == true or nil, id = v.id and tostring(v.id) or nil, from = tostring(v.from), what = v.what:sub(1, 90), keys = type(v.key) == "string" and {v.key} or nil, grade = v.grade, seen = v.seen, evidence = v.evidence, who = v.who and tostring(v.who) or nil,
           fine = v.fine, area = type(v.area) == "string" and v.area or nil, day = tonumber(v.day), due = due, state = due and (due >= 1 and "open" or "paid") or grade > 1 and "open" or "paid", worst = v.worst == true or nil, dead = v.dead == true or nil, gun = v.gun == true or nil, own = v.own == true or nil}
  fresh[x.id] = fresh[x.id] or vh.ticks()
  if not old and not due and grade == 1 and x.fine > 0 then collect(x) end      -- a small one costs its fine, and nobody has asked for it
end)
local courtAt = -99999                            -- Record and court is there and sends summonses
vh.on("court_state", function(_, v) if type(v) == "table" then courtAt = v.summons == true and vh.ticks() or -99999 end end)
vh.on("record_ask", function() book.say() end)
vh.on("record_set", function(_, v)
  book.set(v)
  if type(v) == "table" and v.arrest == true then aft.settleOld() end      -- Traffic stop arrested you: what you owed goes with it
end)
vh.on("record_carry", function(_, v)              -- what Record and court wrote down while this part was off
  if type(v) ~= "table" or v.from == ID then return end
  aft.turn()
  if v.who ~= book.who() then return end
  local had = #book.list + #book.book.convictions
  local new = book.take(v)
  if type(v.reg) == "table" then reg.take(v.reg) end
  if new > 0 then reg.reg().clean = math.min(reg.reg().clean, type(v.reg) == "table" and tonumber(v.reg.clean) or 0) end
  for _, d in ipairs(type(v.decided) == "table" and v.decided or {}) do
    if type(d) == "table" and d.id ~= nil then if d.free then reg.free(tostring(d.id), "not guilty") else book.set{id = d.id, state = "closed"} end end
  end
  book.save()
  vh.emit("record_carried", {from = ID, who = v.who})
  log("taken over from " .. tostring(v.from) .. ": " .. new .. " new, " .. had .. " were there")
  if new > 0 then vh.notify("Police: what was written down while Police Supremacy was off stands in your register now") end
  book.say()
  reg.say()
end)
-- A car of yours was stolen and you reported it ("car_theft" {id, name, area, signal: its tracker sends}, from whoever looks after your cars). The police look for
-- it for one to three days: "car_theft_over" {id, found}. Where it stands then is not theirs to say.
local thefts = vh.store.get("thefts", nil)
thefts = type(thefts) == "table" and thefts or {}
vh.on("car_theft", function(_, v)
  if type(v) ~= "table" or v.id == nil or #thefts >= 10 or inMission() then return end
  for _, t in ipairs(thefts) do if t.id == tostring(v.id) then return end end
  local t = {id = tostring(v.id):sub(1, 60), name = tostring(v.name or "your car"):sub(1, 40), day = S.day(), due = S.day() + (v.signal == true and 1 or math.random(1, 3)), found = v.signal == true or math.random(100) <= (beat.patrols() and 80 or 60)}
  thefts[#thefts + 1] = t
  vh.store.set("thefts", thefts)
  vh.emit("mail", {from = ID, sender = "Vice City Police", subject = "Your report: " .. t.name, text = "We have written it down: " .. t.name .. (type(v.area) == "string" and ", taken in " .. v.area:sub(1, 40) or "") .. ". Every patrol has the number now. You hear from us within three days."})
  log("a stolen car is reported: " .. t.name)
end)
local function tickThefts()                       -- once a second
  for i = #thefts, 1, -1 do
    local t = thefts[i]
    local today = S.day()
    if type(t) ~= "table" or tonumber(t.due) == nil then table.remove(thefts, i)
    elseif today >= t.due or today < (tonumber(t.day) or today) - 3 then      -- or an older save was loaded
      table.remove(thefts, i)
      vh.store.set("thefts", thefts)
      vh.emit("car_theft_over", {from = ID, id = t.id, found = t.found == true})
      vh.emit("mail", {from = ID, sender = "Vice City Police", subject = "Your report: " .. t.name, text = t.found and "We have found it: " .. t.name .. ". It is yours again." or "We have not found it: " .. t.name .. ". The search is over. Show this letter to your insurance."})
      log("the stolen car: " .. t.name .. (t.found and ", found" or ", not found"))
    end
  end
end
vh.on("verdict", function(_, v)
  if type(v) ~= "table" then return end
  if v.id ~= nil and v.result ~= "free" and v.result ~= nil then
    local c = book.convict(v)
    if c then c.verdict = v.from == "court" or nil; if v.result == "probation" then c.probation = true end book.save() end
  end
  book.set{id = v.id, state = v.id and "closed" or nil, probation = v.result == "probation" and tonumber(v.days) or nil}
  if v.id ~= nil and v.result == "free" then reg.free(tostring(v.id), "not guilty") end      -- nothing is left of it
end)

local chargeIt, letGo                              -- both below: a witness on the phone; the violent deed, into the record
-- ---------------------------------------------------------------------------------------------------- papers and fines
local economy, economyAt = nil, -99999
local billedAt = -99999
local function hasEconomy() return vh.ticks() - economyAt < 10000 end
vh.on("economy", function(_, v)
  economy, economyAt = type(v) == "table" and v or {}, vh.ticks()
  if aft.fines and vh.ticks() - billedAt > 10000 and aft.fines.heard(economy) then      -- all bills are paid, so ours are too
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
local function atOnce(sum)                        -- without Economy: what you have on you. Answers how much that was
  local part = math.floor(math.min(sum, vh.cash() or 0))
  return part > 0 and vh.cash_take(part) and part or 0
end
local function billed(sum, what, id)              -- with Economy; id: paying the bill settles this entry
  billedAt = vh.ticks()
  vh.emit("bill", {from = "Police", what = what, amount = sum, kind = "fine", offence = id, t = S.minute()})
end
function aft.settleOld()                          -- an arrest settles the unpaid fines as well, or the reminders go on and end in the next warrant
  local due = not hasEconomy() and book.due() or 0
  if due < 1 then return end
  local part = atOnce(due)
  for _, x in ipairs(aft.fines.paid(book.paid())) do vh.emit("record_set", x) end
  log("arrested: $" .. due .. " of old fines settled, $" .. part .. " of it paid")
  vh.notify("Police: what you still owed is settled with it, $" .. part)
end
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
  if not hasEconomy() then due = sum - atOnce(sum) end
  local x = offend(text, {keys = list, grade = grade, who = who, fine = sum, due = due, deed = "traffic"})
  if hasEconomy() then billed(sum, text, x and x.id) elseif due > 0 and x then aft.fines.owes(x.id) end
  return sum, text, not hasEconomy() and due or 0
end
function collect(x)
  local sum = math.floor(x.fine * cfg.fines / 100)
  if sum < 1 then return end
  tally("fines", sum)
  local due = hasEconomy() and sum or sum - atOnce(sum)
  x.fine, x.due, x.state, x.billed = sum, due, due > 0 and "open" or "paid", S.day()
  book.save()
  vh.emit("record_set", {id = x.id, state = x.state, due = due, paid = sum - due})
  if hasEconomy() then billed(sum, x.what, x.id) elseif due > 0 then aft.fines.owes(x.id) end
  vh.notify("Police: a fine of $" .. sum .. " for " .. x.what .. (hasEconomy() and ". It is on your bills" or due > 0 and ". You still owe $" .. due or ""))
  log("collected, $" .. sum .. ", still open $" .. due .. ": " .. x.what)
end
local startedAt = vh.ticks()
local function ordersOut()                        -- no court takes them: what is open gets a sum, and paying it is the end of it
  local now = vh.ticks()
  if now - startedAt < 20000 or now - courtAt < 15000 then return end
  local got = book.order(function(sum) return cfg.fines > 0 and S.cost(sum * cfg.fines / 100) or 0 end, function(e) return aft.known.holds(e) or aft.detective.holds(e) end)
  for _, e in ipairs(got) do
    if e.due > 0 then
      tally("fines", e.due)
      if hasEconomy() then billed(e.due, e.what, e.id) else aft.fines.owes(e.id) end
      vh.emit("mail", {from = ID, sender = "Police", subject = "Penalty order", text = "The matter: " .. e.what .. ". It does not go to court. You pay $" .. e.due .. ", and it is closed.", app = "phone.docs", path = "d:" .. ID .. "|record"})
      vh.notify("Police: a penalty order of $" .. e.due .. " for " .. e.what)
    end
    if book.violent(e) then noGun(10, e.what) end
    log("penalty order, $" .. e.due .. ": " .. e.what)
  end
  if #got > 0 then book.say() end
end
local function payUpAll()                         -- the row, or the button on the paper
  aft.turn()                                       -- nobody pays the fines of the other one
  local due = book.due()
  if due < 1 then return vh.notify("Police: you owe nothing") end
  local bank = hasEconomy()
  if bank then due = aft.fines.cash() end          -- what was asked for while Economy was off is no bill there
  if bank and due < 1 then return vh.notify("Police: your fines are bills. Pay them in the bank app") end
  local part = math.floor(math.min(due, vh.cash() or 0))
  if part < 1 or not vh.cash_take(part) then return vh.notify("Police: you have no money on you") end
  if bank then aft.fines.pay(part) else for _, x in ipairs(aft.fines.paid(book.paid(part))) do vh.emit("record_set", x) end end      -- the court counts it
  if book.due() > 0 then return vh.notify("Police: $" .. part .. " paid, $" .. book.due() .. " to go") end
  local was = book.book.warrant
  if was then book.set{warrant = false} end
  vh.notify("Police: $" .. part .. " paid" .. (was and ". The warrant is gone" or ". You owe nothing"))
  book.say()
end
-- The register: levels, ways out, who may do what.
local guns, gunsAt = nil, -99999                  -- from the part Gun permits
vh.on("gun_law", function(_, v) if type(v) == "table" then guns, gunsAt = v, vh.ticks() end end)
local function payFor(sum, what)                  -- a price: the wallet first, else the account
  sum = math.floor(sum)
  if sum < 1 then return true end
  if aft.turn() then return false end              -- it was the other one who was asked
  local ok = false
  if (vh.cash() or 0) >= sum and sum <= 20000 then ok = vh.cash_take(sum) == true
  elseif vh.bank and (vh.bank() or 0) >= sum then ok = vh.bank_take(sum) == true end
  if ok then vh.emit("expense", {from = ID, what = what, sum = sum, t = S.minute()}) end
  return ok
end
local setTone                                     -- below, once the settings are there
reg = load(vh.read_file("register.lua"), "=register")()(vh, ID, book, {S = S, cfg = function() return {tone = cfg and cfg.tone or 1, stays = cfg and cfg.stays or 1} end,
  running = function(id) return vh.better and vh.better.running and vh.better.running(id) == true or false end, wallet = function() return hasLicence() and licence or nil end,
  guns = function() return vh.ticks() - gunsAt < 25000 and guns or nil end, pay = payFor, offend = function(what, e) return offend(what, e) end, economy = hasEconomy, court = function() return vh.ticks() - courtAt < 15000 end,
  chosen = function() return vh.store.get("tone_chosen", false) == true end, setTone = function(v) setTone(v) end, payFine = payUpAll})
local function tellTone() vh.emit("tone", {value = reg.tone(), from = ID, chosen = vh.store.get("tone_chosen", false) == true}) end
vh.on("register_ask", function() reg.say() end)
vh.on("may_ask", function(_, v) reg.onMay(v) end)
vh.on("tone_ask", function() tellTone() end)
vh.on("vouch", function(_, v) reg.onVouch(v) end)
vh.on("course_done", function(_, v)               -- the driving school and Traffic rules have a course of their own: it counts for one of yours
  if type(v) ~= "table" then return end
  reg.coursed(v.id or "drive")
  if v.id == nil or v.id == "drive" then for _, c in ipairs(book.book.convictions) do for _, w in ipairs(reg.ways(c.id)) do if w.act == "course" and w.text == "A driving course" then reg.course(c.id, "drive") return end end end end
end)
vh.on("job_over", function(_, v) if type(v) == "table" and v.good == true and (tonumber(v.pay) or 0) > 0 then reg.worked() end end)
-- What other parts do to it: {act = "report" (a meeting kept), "breach" (probation broken), "note" {what, area}, "clear" {id, why} (an appeal was
-- won), "session" or "judge" {id} (somebody stands at the door of the courthouse)}.
vh.on("register_do", function(_, v)
  if type(v) ~= "table" then return end
  if v.act == "report" then reg.report() elseif v.act == "breach" then reg.breach()
  elseif v.act == "note" and type(v.what) == "string" then reg.note(v.what, type(v.area) == "string" and v.area or nil)
  elseif v.act == "clear" and v.id ~= nil then reg.free(tostring(v.id), type(v.why) == "string" and v.why or "the court cleared it")
  elseif v.act == "appealed" and v.id ~= nil then local c = book.conviction(tostring(v.id)) if c then c.appealed = true; book.save() end
  elseif v.act == "harder" and v.id ~= nil then local c = book.conviction(tostring(v.id)) if c and not c.worst then c.base = math.min(60, math.ceil(c.base * 1.25)); reg.shorter(c, "the appeal made it worse") end
  elseif (v.act == "session" or v.act == "judge") and v.id ~= nil then local ok, why = reg.act(v.act, tostring(v.id)); if not ok then ok, why = reg.go(v.act, tostring(v.id)) end if not ok and why then vh.notify("Register: " .. why) end end
  reg.say()
end)
-- What the register does at a stop: {checks, search, warn} as factors, second: another officer comes along. What you did counts, never
-- who you are. An open matter doubles the checks, an offence adds a quarter, a crime more than half, and then they always search.
local function past()
  local f, c = {checks = 1, search = 1, warn = 1}, reg.visible(true)
  if c and c.grade == 3 then f = {checks = 1.6, search = 100, warn = 0, second = true} elseif c then f = {checks = 1.25, search = 1.5, warn = 0.4} end
  if book.open() > 0 then f.checks, f.warn = math.max(2, f.checks), math.min(0.4, f.warn) end
  if reg.known(area()) > 0 then f.warn = f.warn * 0.5 end      -- a note of this district
  if beat and beat.patrols() then f.checks = f.checks * 2 end
  return f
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
  vh.emit("police_called", {from = "police-supremacy"})      -- hears it itself; others learn that no deed and no place made this star
  ownStar = vh.ticks()
  raise(1)
  log("star: " .. why)
end

-- ---------------------------------------------------------------------------------------------------- the traffic stop
local calmUntil = 0                               -- no new stop for a while
local suspectTill = 0                             -- you turned round before a checkpoint: they look closer
local settle, asScene                             -- further down: what giving up costs
local function endStop(text, quiet)
  if not stop then return end
  if beat and stop.cop and beat.mine(stop.cop) then beat.again(stop.cop) else backToWork(stop.cop, stop.copCar) end
  if stop.second then backToWork(stop.second) end
  log("stop over: " .. text)
  if not quiet then vh.notify("Police: " .. text) end
  stop, calmUntil = nil, vh.ticks() + 120000
end
-- The part Traffic stop does the stop when it is there. It has a second to say so; with nobody there it begins at once.
local others                                      -- a stop that Traffic stop does for us: {id, list, cop, who, since, saw}
local answered = false                            -- it has answered before: a mod of its own, without Better Life
local function stopPart() return answered or vh.better and vh.better.running and vh.better.running("traffic-stop") or false end
local asked = 0
local function street(at)                         -- "Ocean Drive, Ocean Beach", as Traffic rules writes it on its tickets
  if not vh.street or not at then return nil end
  local road, _, part, region = vh.street(at)
  part = part or region
  return road and part and road .. ", " .. part or road or part
end
local function pullOver(cop, list, why, pace)        -- pace: {speed, limit} in m/s, when that is what they saw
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
  local f = past()
  if f.second then                                -- a crime stands in your register: two of them come
    for _, c in ipairs(cops) do if c ~= cop and not stop.second and there(c) and not dead(c) and free(c) and not carOf(c) and dist(pos(c), pos(me())) < 60 then stop.second = c end end
    if stop.second then n("TASK::TASK_GO_TO_ENTITY", stop.second, me(), -1, 4.0, 2.0); log("a second officer comes along") end
  end
  vh.emit("stop_ask", {id = stop.ask, from = ID, speed = pace and pace.speed, limit = pace and pace.limit, place = street(pos(me())), search = f.search >= 100 or nil, second = f.second, warn = f.warn < 1 and f.warn or nil, what = list[1] and WORD[list[1]] or why, key = list[1], why = why, fine = fine, grade = grade, who = cop and tostring(cop) or nil,
                       officer = stop.face and "Officer " .. stop.face.name or nil})
  if stopPart() then stop.quietTill = now + 1000 else vh.notify("Police: " .. why .. ". Pull over and stop") end
end
local taken                                       -- set below; the pursuit you gave up in
local function arrestAt(cop, due) aft.out(function()      -- a warrant, or the stop ended in an arrest; you sit in your car: out of it first
  taken, aft.how = ofThis(), nil
  local owed = not hasEconomy() and book.due() or 0
  local sum = math.floor(due * cfg.fines / 100) + owed
  for _, x in ipairs(book.paid()) do vh.emit("record_set", x) end      -- the court and the tickets count it, as after any other arrest
  book.set{warrant = false}
  S.news("The police arrested a driver at a traffic stop", {kind = "police", area = area()})
  if not asScene(2, sum, cop) then settle(2, sum) end
end) end
vh.on("stop_state", function(_, v)
  if type(v) ~= "table" or v.id == nil then return end
  if stop and stop.ask == v.id then
    if v.state == "none" then
      if stop.quietTill then stop.quietTill = nil; vh.notify("Police: " .. stop.why .. ". Pull over and stop") end
      return
    end
    if stop.state ~= "signal" then return end     -- too late: ours is under way
    answered = true
    if stop.second then backToWork(stop.second) end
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
  if v.result == "warning" then reg.note("warned for " .. (o.list[1] and WORD[o.list[1]] or "something small"), area()) end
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
-- What Gun permits says an officer finds on you: nil when nothing is wrong. It books the matter itself ("gun_found").
local function gunMatter(searched, closely)
  local now = guns.now
  local hand, bag = type(now.hand) == "table" and now.hand or nil, searched and type(now.carried) == "table" and now.carried or nil
  if bag and not bag.ok or hand and not hand.ok then return true end
  if not (bag or hand) then return false end
  return searched and (bag and bag.hot or hand and hand.hot) or closely and type(guns.permit) == "table" and guns.permit.fake == true or false
end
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
  local gun = false                              -- Gun permits runs: it looks at the gun by class, and nothing is booked twice
  if guns and guns.off ~= true and type(guns.now) == "table" and vh.ticks() - gunsAt < 25000 then
    local held = vh.weapon(me())
    held = math.type(held) == "integer" and held ~= 0 and not UNARMED[held & 0xFFFFFFFF] and held & 0xFFFFFFFF or nil
    if s.searched or held then                    -- without a search only what is in your hand
      local closely = math.random(4) == 1
      gun = gunMatter(s.searched == true, closely)
      vh.emit("gun_found", {from = ID, key = held, searched = s.searched == true, closely = closely, who = s.face and "Officer " .. s.face.name or nil})
      log("gun permits looks at it: " .. (gun and "something is wrong" or "nothing"))
    end
  elseif s.searched and (p.gun == false or p.forged_gun == true) then   -- the search finds a gun: is there a permit, and is it one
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
  if #list == 0 then return endStop(gun and "everything but the gun is in order" or "everything is in order, drive safely") end
  if #list == 1 and (list[1] == "speed" or list[1] == "crash" or list[1] == "phone" or list[1] == "belt") and math.random(100) <= cfg.warn * (s.knows and 0.5 or 1) * past().warn then
    reg.note("warned for " .. WORD[list[1]], area())
    return endStop("a warning this time. " .. WORD[list[1]] .. " costs next time")
  end
  local sum, text, due = charge(list, s.face and "Officer " .. s.face.name or nil)
  if s.face then beat.angry(s.face, s.cop) end
  if stolen or glass then aft.off(s.car) end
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
    if not s.searched and (not licensed(p) or math.random(100) <= cfg.search * (s.knows and 1.5 or 1) * past().search or now < suspectTill) then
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
  if aft.badgeAt and now - aft.badgeAt < 10000 then uniformOn, blown, closeFor = false, false, 0; return end      -- on duty with Police duty: you are one of them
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
vh.on("duty_badge", function() aft.badgeAt = vh.ticks() end)
local TRIFLE = {speed = true, phone = true, belt = true, wrongway = true, redlight = true, pavement = true, turn = true}   -- what officers let a colleague do
local lastSpeed, checkedCar, phoneSince = 0, nil, nil
local roadLimit, roadLimitAt = nil, -99999        -- from the Traffic rules part: the limit of this road
local offence, offenceAt = nil, -99999            -- and what else the game counted: wrongway, redlight, pavement, hitped
local roadSign                                    -- what its sign says: the limit above has the tolerance in it
vh.on("road_limit", function(_, v) if type(v) == "table" and tonumber(v.limit) then roadLimit, roadSign, roadLimitAt = tonumber(v.limit), tonumber(v.road), vh.ticks() end end)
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
    local c = officer(ped, (what == "speed" or what == "fast") and 80 or 60)      -- too fast is measured, so it reaches further
    if c then pullOver(c, {what}, "we saw that: " .. WORD[what], (what == "speed" or what == "fast") and {speed = speed, limit = now - roadLimitAt < 3000 and roadSign or limit} or nil) end
  elseif speed > 3 and checkedCar ~= car and not uniformOn then     -- each car once: does an officer nearby want to see your papers
    local c = officer(ped, 25)
    if not c then return end
    checkedCar = car
    if n("VEHICLE::IS_VEHICLE_STOLEN", car) and aft.call.reported(car) and math.random(100) <= 60 then pullOver(c, {}, "that car is reported stolen")
    elseif math.random(100) <= cfg.checks * past().checks + (cfg.checks > 0 and book.book.warrant and 30 or 0) + (now < suspectTill and 50 or 0) then pullOver(c, {}, now < suspectTill and "you turned round before the checkpoint" or "a routine check") end
  end
end

-- ---------------------------------------------------------------------------------------------------- criminals
local arrest = load(vh.read_file("arrest.lua"), "=arrest-police")()(vh, {n = n, log = log, from = "police-supremacy"})   -- what becomes of them
local firedAt, nextDeeds = -99999, 0
local function damaged(p, by) return n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, by, true, true) == true end
defence = load(vh.read_file("defence.lua"), "=defence")()(vh, {n = n, there = there, dead = dead, damaged = damaged, log = log, cfg = function() return cfg end, fired = function() return firedAt end,
  unarmed = function() return UNARMED[vh.weapon(me())] == true end, inCar = function() return carOf(me()) ~= nil end,
  officer = function(p) return officer(p, 50, nil, nil, arrest.has) end, busy = function(p) return case and case.ped == p or arrest.has(p) end,
  chase = function() if held then return held.at end return chaseFrom end, ownStar = function() return ownStar end,
  other = function() for id in pairs(ofThis()) do local e = book.find(id) if e and e.grade > 1 then return true end end return false end,      -- something else is written down in this pursuit
  shotAt = function(p) return case and case.ped == p and case.state == "fire" end,
  helpless = function(p) return case and case.ped == p and (case.state == "cuffed" or case.asked and case.state ~= "fire" and vh.ticks() - (case.askedAt or 0) > 4000) or arrest.has(p) or n("TASK::IS_PED_CUFFED", p) == true end})
-- No star is left: who fights or arrests you goes on with it all the same (2026-12-23), so they are told to stop. One with work of his own
-- goes back to it.
function defence.calm()
  local at = pos(me())
  for _, c in ipairs(cops) do
    if there(c) and not dead(c) and not carOf(c) and not arrest.has(c) and dist(pos(c), at) < 30 then
      n("TASK::CLEAR_PED_TASKS", c, false, false)
      if case and case.cop == c then case.next = 0 end
    end
  end
end
local done = {}                                   -- people already dealt with, by tostring(ped), for five minutes: the game
                                                  -- hands out a new object each time, only its text stays the same
-- quiet: the part is switched off, only the suspect is given back. (No function of its own: this file stands at the 200 names Lua allows.)
-- open: nothing is settled, a shooter got away or the officer fell. Whoever sees them next steps in, nobody waits five minutes.
local function endCase(text, quiet, open)
  local c = case
  -- No arrest came of it: whoever was told to keep still hears the world again, and cuffs nobody took over come off.
  if not c.handed and c.still and there(c.ped) and not dead(c.ped) then
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", c.ped, false)
    if c.state == "cuffed" and n("TASK::IS_PED_CUFFED", c.ped) == true then n("TASK::UNCUFF_PED", c.ped) end
  end
  if quiet then return end
  log("case over: " .. text)
  done[tostring(case.ped)] = not open and vh.ticks() or nil
  case = nil
  if c.w and not c.handed and there(c.ped) and not dead(c.ped) then defence.failed(c.w) end
  if not c.handed then backToWork(c.cop, c.copCar) end
end
local function openCase(p, what, cop, onYou)      -- onYou: they went for you, what tickDeeds knows of them
  case = {ped = p, cop = cop, copCar = carOf(cop), what = what, w = onYou, till = vh.ticks() + 60000, next = 0, state = "chase"}
  log(string.format("%s: an officer deals with it", what))
  if cfg.tell then vh.notify(onYou and "Police: an officer saw it and goes for whoever attacked you" or "Police: " .. what .. " nearby, an officer steps in") end
end
local function watchAttackers(now)                -- they went for you: this comes first, also with a star or two of your own
  if case then return end
  local p, what, cop, w = defence.attacker(watched, now)
  if p then done[tostring(p)] = nil; defence.dealt(w); return openCase(p, what, cop, w) end
end
-- Of two who fight the one who hit the other, and was not hit by them. The one who only got the blows is not arrested for it. -> nobody when
-- that one belongs to somebody or was dealt with already; without a mark on either of them, or on both, it is p as ever.
function aft.began(p)
  local at = pos(p)
  for _, q in ipairs(people) do
    if q ~= p and there(q) and dist(pos(q), at) < 4 and n("PED::IS_PED_IN_MELEE_COMBAT", q) == true and damaged(p, q) and not damaged(q, p) then
      if dead(q) or done[tostring(q)] or n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", q) then return nil end
      return q
    end
  end
  return p
end
local function watchPeople(now)
  if case then return end
  for _, p in ipairs(#cops > 0 and people or {}) do      -- no officer within 80 m: nobody could step in, so nobody is asked
    if there(p) and not done[tostring(p)] and not dead(p) then
      local what = n("PED::IS_PED_SHOOTING", p) and "shots fired" or n("PED::IS_PED_JACKING", p) and "a car theft" or n("PED::IS_PED_IN_MELEE_COMBAT", p) and "a fight" or nil
      -- mission people, crew, partner and bodyguards belong to somebody: hands off
      local w = watched[tostring(p)]
      if what == "a fight" and w and not w.began and (w.told or w.reply and now - w.reply < 30000 or damaged(p, me())) then what = nil end      -- you began it, and they only hit back
      if what and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) then
        local c = officer(p, 50)
        if c and what == "a fight" then p = aft.began(p) end
        if c and p and not arrest.has(c) and not arrest.has(p) then return openCase(p, what, c) end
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
  if not there(c.cop) or dead(c.cop) then
    local other = c.state ~= "cuffed" and officer(c.ped, 50, nil, nil, arrest.has)
    if not other then return endCase("the officer is down", nil, c.state ~= "cuffed") end
    log("the officer is down: another one goes on")
    c.cop, c.copCar, c.state, c.next, c.till, c.asked = other, carOf(other), "chase", 0, now + 60000, nil
  end
  if c.state ~= "cuffed" and n("PED::IS_PED_SHOOTING", c.ped) then c.fire, c.till = now, math.max(c.till, now + 30000) end      -- nobody walks off in the middle of a gunfight
  if now > c.till then return endCase("the suspect got away", nil, c.fire ~= nil) end
  local d = dist(pos(c.cop), pos(c.ped))
  if d > 150 then return endCase("the suspect got away", nil, c.fire ~= nil) end
  if c.state == "cuffed" then if now > c.release then endCase("arrested") end return end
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
      c.asked, c.askedAt = true, now
      n("TASK::CLEAR_PED_TASKS", c.ped, true, false)
      if math.random(100) <= 65 then
        c.still = true
        n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", c.ped, true)
        n("TASK::TASK_HANDS_UP", c.ped, 20000, c.cop, -1, 0)
      else n("TASK::TASK_FLEE_PED", c.ped, c.cop, 0, 0) end
    end
    if d < 2.2 and c.asked then
      n("TASK::CUFF_PED", c.ped)
      c.state, c.release = "cuffed", now + 8000
      tally("arrests")
      if not c.w then aft.eye.offer(c.what, c.cop, pos(c.ped)) end      -- did you see it?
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
taken = {}                                        -- the matters of the pursuit in which you gave up
-- One entry for it. What belongs to this pursuit is settled with it: all of it by a sentence, by a fine only what is not severe.
-- Everything else stays open. A killing is never settled with a short sentence after an arrest while a court is there: that decides it.
local function gaveUp(level, sum, due, state)
  local rough
  local court = vh.ticks() - courtAt < 15000
  oneMatter(taken)
  local guilty = {}                               -- giving yourself up says that it was you: what is settled with it is a conviction
  for _, e in ipairs(book.list) do
    if taken[e.id] and e.state == "open" and e.due == 0 then
      if book.violent(e) then rough = rough or e.what end
      if court and book.killing(e) then if state then vh.notify("Police: " .. e.what .. " still goes before the court") end
      elseif state or e.grade < 3 then e.state = "closed"; if e.grade > 1 then guilty[#guilty + 1] = e.id end; vh.emit("record_set", {id = e.id, state = "closed"}) end
    end
  end
  taken = {}
  book.save()
  for _, id in ipairs(guilty) do book.convict{id = id} end
  if rough then noGun(5, rough) end
  if state then return book.add{what = "gave yourself up", keys = {"gaveup"}, grade = level > 1 and 3 or 2, seen = "officer", evidence = 70, state = state} end
  return offend("gave yourself up", {keys = {"gaveup"}, grade = level > 1 and 3 or 2, fine = sum, due = due, deed = "arrest", settled = true})
end
local function payUp(level, sum)
  local due = sum
  if sum < 1 then gaveUp(level, 0, 0)              -- fines at 0 %: it costs nothing, and it is settled all the same
  else
    tally("fines", sum)
    if not hasEconomy() then due = sum - atOnce(sum) end
    local x = gaveUp(level, sum, due)
    if hasEconomy() then billed(sum, aft.how == "held" and "held down by the police" or aft.how == "shot" and "shot down by the police" or "gave yourself up", x and x.id) elseif due > 0 and x then aft.fines.owes(x.id) end
  end
  log("gave up at " .. level .. " star(s), fine " .. sum)
  aft.paid(sum)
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
-- Shot down, or dead in their hands: they wait outside the hospital (after.lua)
aft.H.officer = officer
aft.H.busy = function() return offer ~= nil or stop ~= nil or scene ~= nil end
aft.H.arrest = function(level, ids, cop, more, how)      -- how: you had given up before they looked after you (after.lua)
  taken = ids
  if not how then tally("given") end
  local sum = aft.price(how or "shot", level)
  if not asScene(math.min(2, level), sum, cop, true, nil, more) then settle(level, sum) end
end
-- The game arrested you itself, and you serve the sentence Prison offers: then this pursuit is settled, and no summons follows for it.
vh.on("arrest_served", function()
  taken = aft.matters()
  gaveUp(2, 0, 0, "closed")
  if book.book.warrant then book.set{warrant = false} end
  log("the game's arrest: served, " .. book.open() .. " still open")
end)
-- What it costs you. home: where you gave up, for a sentence that is stopped; place: you stand at the station, and City services waits
function settle(level, sum, home, place)
  if vh.better and vh.better.running("prison") then      -- its question comes; no answer in a minute: the fine
    offer = {level = level, sum = sum, till = vh.ticks() + 60000, scene = place ~= nil}
    return vh.emit("prison_offer", {from = "police-supremacy", fine = sum, home = home, how = aft.how or "arrest"})
  end
  payUp(level, sum)
  if place then vh.emit("own_arrest_end", {how = "fine"}) end
end
function asScene(level, sum, cop, always, forced, more)   -- forced: the game had begun to arrest you; more: cuffed already, a car waits (after.lua)
  -- false: not wanted, or nobody here has a car. always: whatever the row says
  if not (cfg.scene or always) or not vh.better or not vh.better.running("city-services") then return false end
  local ped = me()
  local at = pos(ped)
  defence.calm()                                      -- one who already arrests you goes on with it, star or no star, and the game's arrest wins
  scene = {level = level, sum = sum, state = "asked", till = vh.ticks() + 3000, home = {x = at.x, y = at.y, z = at.z, h = n("ENTITY::GET_ENTITY_HEADING", ped)}}
  local v = {from = "police-supremacy", level = level, fine = sum, ride = RIDE[cfg.ride] or "whole", talk = cfg.talk, waits = cfg.hospital, officer = cop and tostring(cop) or nil, taken = forced or nil, kneel = cfg.kneel == true}
  for k, x in pairs(more or {}) do v[k] = x end
  vh.emit("own_arrest", v)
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
    if v.down == true or v.hurt == true then return aft.wait(s.level, taken, v.down, aft.how or "given") end      -- hurt: first aid comes first (city-services/wounded.lua)
    if v.how ~= "ran" then return end             -- a mission, a load, a switch: that is all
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
-- The game arrests you by itself: an officer had hold of you before you stood still long enough, or you were armed. On 2026-12-26 that ended in
-- the game's own screen for an arrest, and the user wants none of those: it is called off as long as the picture is not dark, and ours goes on.
function aft.group(p)                             -- of the police by the game's own group, whatever the model is called
  local group = there(p) and n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", p)
  return type(group) == "number" and group & 0xFFFFFFFF == COP
end
function aft.nearest(ped, most)                   -- the officer of the street who is nearest to you
  local best, far
  for _, c in ipairs(aft.H.cops(ped, most)) do local d = dist(pos(c), pos(ped)) if not carOf(c) and (not far or d < far) then best, far = c, d end end
  return best
end
local tookAt, tries = -99999, 0
local function takeOver(now, level)               -- true: it is ours now
  local ped = me()
  if not cfg.scene or carOf(ped) then return false end
  if n("PLAYER::IS_PLAYER_BEING_ARRESTED", ped, true) ~= true then return false end
  if not vh.better or not vh.better.running("city-services") then      -- said once: else it looks as if the arrest of ours did not work
    if not aft.alone then
      aft.alone = true
      log("the game arrests you its own way: City services is off, nobody could fetch you")
      vh.notify("Police: the game arrests you its own way. For cuffs and the ride switch on City services")
    end
    return false
  end
  if n("CAM::IS_SCREEN_FADING_OUT") == true then return false end
  if now - tookAt > 20000 then tries = 0 end
  if tries >= 3 then return false end             -- the game insists: then it is its arrest
  local again = now - tookAt < 20000
  tookAt, tries, stillFor = now, tries + 1, 0
  local cop = aft.nearest(ped, 6) or officer(ped, 20) or officer(ped, 12, true, true) or aft.nearest(ped, 20)      -- the one at work is the one who has hold of you
  aft.calm(now, cop)
  n("PLAYER::RESET_PLAYER_ARREST_STATE", ped)
  if not UNARMED[vh.weapon(ped)] then n("WEAPON::SET_CURRENT_PED_WEAPON", ped, 0x5595784F, true, 0, false, false, 0) end
  if case and case.cop == cop then endCase("you are arrested") end
  taken = ofThis()
  vh.emit("gave_up", {from = ID, level = math.max(level, 1)})
  n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", ped)
  local sum = aft.price(again and aft.how or aft.taken(now), math.max(level, 1))
  log(string.format("the game began to arrest you at %d star(s): called off, ours takes over", level))
  if not asScene(math.max(level, 1), sum, cop, nil, true) then settle(math.max(level, 1), sum) end
  return true
end
local function tickSurrender(now, level)
  local ped = me()
  if aft.tackled.down(now) then stillFor = 0; return end      -- brought down: lying there is no giving up
  if cfg.surrender then aft.hint(now, level, chaseFrom, ped) end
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
  local d = defence.pending()
  if d and d.told then stillFor = 0; return end      -- told to stay: that is no giving up
  if not cfg.surrender or not quiet or n("PLAYER::IS_PLAYER_BEING_ARRESTED", ped, true) then stillFor = 0; return end
  local cop = officer(ped, 20) or officer(ped, 3, true)         -- right beside you nothing is in between, whatever the look says
  if not cop and case and case.state ~= "cuffed" then           -- the only one near deals with somebody else: you go first (2026-12-23, a fight
    local c = officer(ped, 20, nil, true)                       -- nearby and nobody took you in, until the game arrested you itself)
    if c and c == case.cop then cop = c end
  end
  if not cop then stillFor = 0; return end
  local far, fast = dist(pos(cop), pos(ped)), n("ENTITY::GET_ENTITY_SPEED", ped)
  -- He takes hold of you and pushes you about for seconds, up to 2.8 m/s: that is no running away as long as you press no key to walk.
  if fast > 0.3 and (far >= 3 and not aft.gunpoint.kneels() or walks()) then stillFor = 0; return end
  stillFor = stillFor + 1
  aft.stood = now
  if stillFor == 2 then vh.notify("Police: hands where we can see them. Keep still") end
  -- Close by it takes half as long: the game's own arrest began six to ten seconds after he stood beside you (2026-12-23) and won.
  if stillFor < (far < 8 and 5 or 10) then return end
  stillFor = 0
  if case and case.cop == cop then endCase("you gave yourself up") end
  taken = ofThis()
  vh.emit("gave_up", {from = ID, level = level})    -- the stars go because you gave up, not because you got away
  n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", ped)
  local sum = aft.price("given", level)
  tally("given")
  if level > 1 then S.news("Somebody gave up to the police after a chase", {kind = "police", area = area()}) end      -- one star is no chase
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

-- ---------------------------------------------------------------------------------------------------- shooting, hurting, killing
-- What you do to people. It is written down when it brought stars, an officer saw it or a witness reported it: one matter for a
-- pursuit, with its worst charge. Hit by your car is not in here: that is a driving offence. The game tells who was damaged by you
-- (HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY) and who is dead; that both go with this pursuit is by time alone, half a minute.
local CHARGE = {{"shooting in the street", 2}, {"hurting somebody", 2}, {"attacking an officer", 3}, {"killing somebody", 3}, {"killing several people", 3, true}, {"killing an officer", 3, true}}      -- true: the worst, until a pardon
local deed                                        -- not written down yet: {rank, at, seen, own, gun}
local killed = 0                                  -- in this pursuit
local STAY, STAYED = 40, 20000                    -- the other one began: who stays within so many metres for so long gets a note, no more
local charged                                     -- this pursuit's matter: {id, rank}
function defence.pending() return deed and deed.own and (deed.rank == 2 or deed.rank == 4) and not charged and deed or nil end      -- they began, and it is not decided yet
local function did(rank, now, seen, own)          -- own: they began. One deed that was not in defence, and none of it was
  if not deed then deed = {rank = rank, at = now, since = now, seen = seen, own = own, place = pos(me())}
  elseif rank > deed.rank then deed.rank, deed.at, deed.seen, deed.own = rank, now, deed.seen or seen, own and (deed.own or deed.rank == 1)
  else deed.at, deed.seen, deed.own = now, deed.seen or seen, deed.own and (own or rank == 1) end
  if now - firedAt < 3000 then deed.gun = true end
end
function chargeIt(seen)                           -- write it down; false: there is nothing, or the matter is as bad already
  local d = deed
  if not d then return false end
  deed = nil
  local what, grade, worst = CHARGE[d.rank][1], CHARGE[d.rank][2], CHARGE[d.rank][3]
  local x = charged and book.find(charged.id)
  if x and x.state == "open" then
    if d.rank > charged.rank then
      charged.rank = d.rank
      x.what, x.grade, x.worst, x.gun, x.own = what, grade, worst, x.gun or d.gun, x.own and d.own or nil
      book.save()
      vh.emit("offence", {id = x.id, from = ID, what = what, grade = grade, seen = x.seen, evidence = x.evidence, fine = x.fine, area = x.area, day = x.day, violent = true, worst = x.worst, gun = x.gun, own = x.own})
      book.say()
      log("the charge is worse now: " .. what)
    end
    return true
  end
  x = offend(what, {keys = {"violence"}, grade = grade, seen = seen, evidence = seen == "witness" and 50 or 70, state = "open", deed = "crime", worst = worst, gun = d.gun, own = d.own or nil, at = d.place})      -- where it was done, not where they took you
  charged = x and {id = x.id, rank = d.rank} or nil
  if x then log("written down: " .. what .. ", seen by " .. seen) end
  return x ~= nil
end
-- Between two looks half a second apart: who began, and a single shot, which is over in a moment. Only while tickDeeds runs: not in a
-- mission, a scene or a dark screen.
defence.at = -99999
function defence.between(now)
  local ped = now - defence.at < 1000 and me()
  if not ped then return end
  -- A shot of yours lasts one picture, so it is asked in every one. Whether you are alive is asked when one fell or a look is due.
  if n("PED::IS_PED_SHOOTING", ped) then if dead(ped) then return end firedAt, defence.shot = now, now end
  if defence.due(now) and not dead(ped) then defence.quick(watched, now, ped) end
end
local function tickDeeds(now, level)
  local ped = me()
  if inMission() then deed, watched, defence.at = nil, {}, -99999; return end
  defence.at = now
  defence.quick(watched, now, ped)
  if not chaseFrom then charged = nil; if not deed then killed = 0 end end
  if defence.shot and now - defence.shot < 1000 or n("PED::IS_PED_SHOOTING", ped) then
    defence.shot = nil
    firedAt = math.max(firedAt, now)
    if not aft.shots(now) then did(1, now) end
  end
  if now >= nextDeeds then
    nextDeeds = now + 1000
    local driving = carOf(ped) and now - firedAt > 3000
    local here = pos(ped)                         -- once a look, not once for each of up to 32 people
    for _, group in ipairs({people, cops}) do
      for _, p in ipairs(group) do
        local key, is = tostring(p), there(p)
        if is and not watched[key] and (group == cops or n("PED::IS_PED_HUMAN", p)) then
          watched[key] = {ped = p, cop = group == cops, was = damaged(p, ped) and now - firedAt > 3000, old = damaged(ped, p)}
        end
        local w = watched[key]                    -- who hit you, shot or went for you before you did anything to them
        if w and aft.gunman(key, now) then w.was = true end      -- you were sent after them
        if w then w.at, w.near, w.here = now, dist(pos(p), here), is and now or nil end      -- here: they were there in this look
        if w and group == people then defence.look(w, now, ped) end
      end
    end
    for key, w in pairs(watched) do
      if w.here ~= now and not there(w.ped) then watched[key] = nil
      else
        local gone = dead(w.ped)
        if not w.was and damaged(w.ped, ped) then
          local ended = gone and not defence.byOther(w.ped, ped)      -- by you: somebody you had hit and an officer shot is no killing of yours
          if driving then defence.car(w, now)
          elseif w.cop or not (gone and not ended and w.fists) and not defence.fists(w, now, ped) then
            local own = w.began == true and not w.over
            if not w.told then defence.foul(now, own); defence.defended(w, now) end
            if ended then killed = killed + 1 end
            if ended or not w.told then did(ended and (w.cop and 6 or killed >= 3 and 5 or 4) or w.cop and 3 or 2, now, not gone and officer(ped, 60, false, true) and "officer" or nil, own) end
            w.told = true
          end
        end
        if gone or (w.at == now and w.near or dist(pos(w.ped), here)) > 150 then watched[key] = nil end      -- measured a moment ago, or asked
      end
    end
  end
  if not deed then
    if held or level > 0 then
      local gone, news = defence.star(now, held and held.level or level)
      if gone then
        if held then letGo() end
        if level > 0 then n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", ped); defence.calm() end
        if news then vh.notify("Police: they began, and you only used your fists. Nothing against you") end
      end
    end
    return
  end
  if held or aft.call.coming then deed.at = now; return end          -- a witness decides it, or the patrol is on its way
  if defence.pending() then                               -- they began: stay, and the officers hear how it was
    if dist(pos(ped), deed.place) > STAY then
      log("they began, but you left: a matter all the same")
      vh.notify("Police: they began, but you left. Now a court has to believe you")
      if deed.stars and level < deed.stars then ownStar = now; raise(deed.stars) end      -- they had waited
    elseif now - deed.since < STAYED then
      if not deed.told and (level > 0 or deed.seen) then deed.told = true; vh.notify("Police: they began. Stay here, and it is only a note") end
      -- Nobody can stay while officers fight him: the stars of this fight wait as well, and come back when you leave.
      if level > 0 and cfg.stay and defence.only(now, level) and defence.clear(now) then
        deed.stars, deed.seen = math.max(deed.stars or 0, level), deed.seen or "officer"
        n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", ped)
        defence.calm()
        log("they began: " .. level .. " star(s) wait while you stay")
      end
      return
    else
      if level > 0 or deed.seen then reg.note("defended yourself", area()); vh.notify("Police: it was self-defence. An officer made a note, nothing more"); log("self-defence: a note") end
      deed = nil
      return
    end
  end
  if level > 0 or deed.seen then chargeIt("officer") elseif now - deed.at > 60000 then deed = nil end
end

-- ---------------------------------------------------------------------------------------------------- witnesses, and blood on you
local levelWas, again = 0, {}                     -- held: {level, who, mark, till, asked = {}}
local HUSH = 100
function letGo(text)
  aft.call.drop()
  if not held then return end
  if held.mark then vh.marker_remove(held.mark) end
  held = nil
  if text then vh.notify("Police: " .. text) end
end
function aft.written()                            -- what a witness said is in the record
  if defence.pending() then deed.seen, deed.since = "witness", vh.ticks() return true end
  if not chargeIt("witness") then offend("reported by a witness", {keys = {"witness"}, grade = 2, seen = "witness", evidence = 50, state = "open", deed = "crime"}) end
end
function aft.arrive(level)                        -- they are here
  ownStar = vh.ticks()
  raise(level)
  if aft.written() then return log("witness called: they began, " .. level .. " star(s)") end
  log("witness called: " .. level .. " star(s)")
end
local function report(atOnce)                     -- the call went through: the stars come after all
  local level = held.level
  if defence.pending() and cfg.stay and dist(pos(me()), deed.place) <= STAY then      -- the caller saw who began, too
    letGo()
    deed.seen, deed.since, deed.stars, deed.told = "witness", vh.ticks(), math.max(deed.stars or 0, level), true
    vh.notify("Police: the caller saw that they began. Stay here, and it is only a note")
    return log("witness called: they began, " .. level .. " star(s) wait while you stay")
  end
  if cfg.arrival and not atOnce then letGo() return aft.call.expect(level) end      -- call.lua: they need their time
  letGo("the call went through, they are coming")
  aft.arrive(level)
end
-- A passer-by rang about shots (City services): when those were yours, the patrol comes for you and not only to look. On 2026-12-30 one came,
-- took notes and drove off again.
vh.on("passer_call", function(_, v)
  if type(v) ~= "table" or not tonumber(v.x) or not tonumber(v.y) or not deed or held or aft.call.coming or inMission() then return end
  if deed.own or dist(deed.place, {x = v.x, y = v.y, z = tonumber(v.z) or deed.place.z}) > 80 then return end
  if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me()) or 0) > 0 then return end
  log("a passer-by rang about what you did: " .. CHARGE[deed.rank][1])
  aft.call.expect(deed.rank >= 3 and 2 or 1)
end)
-- Somebody robs or attacks you by the word of another part (Street life): whoever they are, they began.
vh.on("attacker", function(_, v)
  local w = type(v) == "table" and type(v.who) == "string" and watched[v.who]
  if w and not w.told and not w.was then w.began, w.beganAt = true, vh.ticks() end
end)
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
    tally("unseen")
    deed = nil                                    -- and what nobody saw is written down nowhere
    log("nobody saw it, " .. held.level .. " star(s) taken back")
    return letGo(next(held.asked) and "nobody is left who would call" or "nobody saw it")
  end
  held.asked[tostring(held.who)] = true
  held.till, held.talk = now + 12000, nil
  aft.call.face(held.who)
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
vh.on("made_good", function() if held or aft.call.coming then if not held then aft.call.drop() vh.notify("Police: you stayed and helped: the caller takes it back") end letGo("you stayed and helped: nobody calls the police"); log("the call is off, you helped") end end)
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
  vh.emit("expense", {from = ID, what = "a witness", sum = HUSH, kind = "dark", t = S.minute()})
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
    aft.call.wait(held, now)
    if now >= held.till then return report() end
    return
  end
  if was > 0 or level == 0 or level > 2 or now - ownStar < 3000 then return end
  if #again > 4 and now - again[#again - 4] < 60000 then return end
  if vh.has("mission") and vh.mission() ~= false then return end        -- in a mission, or it can't be told: the game's own way
  look()
  if officer(ped, 80, false, true) or officer(ped, 25, true, true) then return end         -- they saw it, or stand next to it
  held = {level = level, asked = {}, at = now}
  again[#again + 1] = now
  if #again > 8 then table.remove(again, 1) end
  n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", ped)
  levelWas = 0
  nextWitness(now)
end
local bloody, bloodyAt, seenBy, bloodCalm = 0, -99999, nil, 0
vh.on("body", function(_, v) if type(v) == "table" then bloody, bloodyAt = tonumber(v.blood) or 0, vh.ticks() end end)
vh.on("custody", function(_, v) if type(v) == "table" and v.on then bloodCalm = math.max(bloodCalm, vh.ticks() + 6000) end end)   -- Prison: they have you already
vh.on("own_arrest_state", function(_, v)          -- and so has whoever arrests you, also when Traffic stop asked for it
  if type(v) == "table" and v.state ~= "over" and v.state ~= "refused" then bloodCalm = math.max(bloodCalm, vh.ticks() + 6000) end
end)
local function tickBlood(now)
  if not cfg.blood or bloody < 50 or now - bloodyAt > 6000 or now < bloodCalm or uniformOn or carOf(me()) then seenBy = nil; return end
  local c = officer(me(), 14)
  if not seenBy then
    if not c then return end
    seenBy = {since = now, at = now}
    vh.notify("Police: an officer stares at the blood on you. Get out of sight, slowly")
  elseif c then
    if now - seenBy.since > 9000 then seenBy, bloodCalm = nil, now + 180000; star("blood on the clothes") end
  elseif not officer(me(), 30) then
    seenBy, bloodCalm = nil, now + 60000
    vh.notify("Police: they lost interest")
  else seenBy.since = seenBy.since + now - seenBy.at end      -- too far off to see it: the nine seconds wait
  if seenBy then seenBy.at = now end
end

-- ---------------------------------------------------------------------------------------------------- measuring: reads only (measure.lua)
local measuring = load(vh.read_file("measure.lua"), "=measure")()(vh, {n = n, me = me, there = there, dead = dead, pos = pos, dist = dist, carOf = carOf, wanted = wanted,
  cops = function() return cops end, people = function() return people end, unarmed = UNARMED})
-- ---------------------------------------------------------------------------------------------------- the clock
local nextTick, nextLook, nextSay = 0, 0, 0
vh.on_frame(function()
  local now = vh.ticks()
  drawCall(now)
  aft.call.draw(now)
  if cap and now >= cap.till then capBack() end
  if now < nextTick then return defence.between(now) end
  nextTick = now + 500
  if now >= nextSay then nextSay = now + 5000; vh.emit("police_supremacy", {}); book.say(); if reg.fresh() then reg.say(); reg.page(regPage) end end   -- others leave fines to this mod
  if others and now - others.since > 180000 then others = nil; log("Traffic stop says nothing more") end
  if offer and now > offer.till then decided(false) end
  if scene then tickScene(now) end
  if scene or offer then bloodCalm = math.max(bloodCalm, now + 6000) end      -- they have you already
  local ped = me()
  if measuring.on() and ped and not dead(ped) and not n("CAM::IS_SCREEN_FADED_OUT") then   -- also in missions: it only reads
    if now >= nextLook then nextLook = now + 1000; look() end
    if scene then vh.emit("own_arrest_stop", {}); scene = nil end
    letGo()
    levelWas = wanted()
    if stop then endStop("called off, measuring", true) end
    if case then endCase("called off, measuring") end
    arrest.stop("called off, measuring")
    return measuring.tick(now)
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
    aft.calm(now)
    return
  end
  aft.calm()
  if now - downAt < 3000 or aft.aided(now) then   -- you are down, or officers give you first aid: the ambulance comes first
    letGo()
    levelWas, stillFor = wanted(), 0
    if stop then endStop("called off", true) end
    if case then tickCase(now) end
    return
  end
  if takeOver(now, wanted()) then levelWas = 0 return end
  if aft.call.tick(now, wanted()) then levelWas = wanted() end      -- the stars of the game count, and nobody is asked about them
  tickWitness(now, wanted())
  local level = wanted()
  tickUniform(now, level)
  level = wanted()
  pursuit(now, level)
  tickDeeds(now, level)
  level = wanted()
  if level == 0 then tickBlood(now) else seenBy = nil end
  if stop then tickStop(now) elseif level == 0 and cfg.traffic then aft.call.drives(now) watchDriving(now) end
  if level <= 2 then watchAttackers(now) end
  if case then tickCase(now) elseif level == 0 and cfg.crime then watchPeople(now) end
  tickClothes(now, level)
  aft.tick(now, level)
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
  if book.book.warrant then
    items[#items + 1] = {kind = "text", text = due > 0 and "There is a warrant for you. Pay what you owe and it is gone. If not, the next stop ends in an arrest."
      or "There is a warrant for you, and it is not about money. Begin your sentence on the page of Prison, or see a bondsman at the court. If not, the next stop ends in an arrest."}
  end
  local guilty = book.convicted()
  if guilty then items[#items + 1] = {kind = "text", text = "You were found guilty: " .. guilty.what .. ". Days until your record counts as clean: " .. guilty.days} end
  if book.probation() then items[#items + 1] = {kind = "text", text = "You are on probation. Days left: " .. book.probation()} end
  if due > 0 then items[#items + 1] = {kind = "button", text = "Pay what you owe", right = "$" .. due, act = "pay", why = hasEconomy() and "Your fines are bills: pay them in the bank app" or nil} end
  vh.emit("docs", {from = "police-supremacy", list = {{id = "record", group = "Police", name = "Police record", sub = count.fines > 0 and "$" .. count.fines .. " in fines" or "Nothing against you", tone = count.fines > 0 and "warn" or "good", items = items}, reg.paper()}})
end)
vh.on("doc_do", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  if v.act == "pay" then return payUpAll() end
  local _, more = reg.press(v.act)
  if more == "pay" then payUpAll() end
  reg.say()
end)
vh.on("save_loaded", function() letGo(); aft.call.forget(); book.reload(); aft.known.reload(); reg.say() end)      -- the store belongs to this save again
vh.on("player_spawned", function() aft.spawned(); if aft.eye then aft.detective.reset(); aft.eye.reset() end; others, suspectTill = nil, 0; fresh, chaseFrom, deed, charged, watched = {}, nil, nil, nil, {}; killed = 0; defence.reset(); if beat then beat.reset() end; letGo(); aft.call.forget(); levelWas, seenBy, worn = 0, nil, nil; if case then endCase("a new start", true) end; stop, case, lastSpeed, checkedCar = nil, nil, 0, nil; offer, scene = nil, nil; arrest.stop("the game was loaded") end)
local function ended(why)                         -- by its name, so that the test can run it
  measuring.set(false)
  if why == "load" or why == "undo" or why == "fresh" then letGo() end      -- another save: its stars are its own
  if held then report(true) elseif aft.call.coming then local level = aft.call.coming.level letGo() aft.arrive(level) end      -- switched off during a call: the game gets its stars back
  capBack()
  if stop then backToWork(stop.cop, stop.copCar) end
  if case and not case.handed then backToWork(case.cop, case.copCar); endCase("off", true) end
  arrest.stop()
  if aft.eye then aft.detective.over("the mod stops"); aft.eye.over("the mod stops") end
  if beat then beat.stop("switched off") end
  if scene or offer and offer.scene then vh.emit("own_arrest_stop", {}) end
  offer, scene = nil, nil
  reg.stop()
end
vh.on_stop(function(why) ended(why) end)

-- ---------------------------------------------------------------------------------------------------- page
local page = vh.page("Police Supremacy")
regPage = vh.page("Register")
page:section("Now")
page:status("Officers near you", function() return #cops end)
page:status("Traffic stop", function()
  return stop and ({signal = "pull over and stop", coming = "an officer is coming", papers = "your papers are checked", search = "the car is searched"})[stop.state] or "none"
end)
page:status("Criminal", function() return case and case.what .. (case.state == "cuffed" and ", arrested" or case.state == "fire" and ", shoots" or "") or "none" end)
page:status("Last arrest", arrest.text)
page:help("With City services (and experimental spawning) a patrol car fetches them. Otherwise the officer leads them away on foot. In testing.")
page:status("Witness", function() return held and string.format("calls in %d s, %d stars", math.max(0, math.ceil((held.till - vh.ticks()) / 1000)), held.level) or aft.call.coming and "got through, the police come in " .. aft.call.left(vh.ticks()) .. " s" or "none" end)
page:action("Pay the witness ($100)", hush)
page:help("Stand next to the person with the red marker. The call is off, unless somebody else saw it too.")
page:status("Your uniform", function() return not cfg.uniform and "not used" or uniformOn and "fools them from afar" or blown and "they saw through it" or "none" end)
page:section("Your record")
page:status("Entries", function() return #book.list == 0 and "none" or #book.list .. ", " .. book.open() .. " open" end)
page:status("You owe the police", function() return "$" .. book.due() end)
page:status("Warrant", function() return book.book.warrant and "yes: the next stop ends in an arrest" or "no" end)
page:status("On probation", function() local d = book.probation() return d and d .. " days left" or "no" end)
page:status("Found guilty of", function() local c = book.convicted() return c and c.what .. ", counts for " .. c.days .. " more days" or "nothing" end)
page:action("Pay what you owe", payUpAll)
page:help("Small entries are forgotten after seven days of the game, middle ones after twenty. The same thing again costs a quarter more each time. Unpaid: two reminders, a day apart, then a warrant.")
for _, r in ipairs({{"Your face", "face"}, {"Your clothes", "clothes"}, {"Your car", "car"}, {"A camera", "camera"}}) do page:status(r[1], function() return aft.known and aft.known.line(r[2]) or "-" end) end
page:status("Investigations", function() return not (aft.known and cfg.known) and "off" or not cfg.showknown and "hidden" or aft.known.count() end)
page:help("What the police know about you, also without stars. Other clothes and another car help, a mask helps before the deed and not after it.")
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
  {id = "later", label = "Stolen cars are reported later", default = true, help = "In testing. Officers know a stolen car only once it is reported: after a minute or two when somebody watched you take it, else after four to nine minutes. Off: at once."},
  {id = "fines", label = "Fines", min = 0, max = 300, step = 25, default = 100, unit = "%", help = "With Economy & money balancer they become bills, and points go on your licence."},
  {id = "crime", label = "Police deal with criminals", section = "Police work", default = true, help = "Fights, car thefts and shootings among people near an officer."},
  {id = "attackers", label = "Who attacks you is arrested", default = true, help = "In testing. When an officer sees somebody hit you or shoot at you, they are arrested, also when they run. Not when you aimed at them first."},
  {id = "fists", label = "Fists in self-defence are no deed", default = true, help = "In testing. They began, and you only use your hands: no star, no note. A weapon, or a blow for somebody who runs away, counts as before."},
  {id = "stay", label = "Stars wait after self-defence", default = true, help = "In testing. They began, and it was more than your fists: stay near for 20 seconds and it is only a note. Your stars wait meanwhile. Leave, and they are back."},
  {id = "tell", label = "Messages about it", default = true},
  {id = "witness", label = "No witness, no stars", section = "What people see", default = true, help = "One or two stars, no officer near: only a person with a clear view of you calls the police, after 12 seconds. Aim at them or pay them and they don't. Not in missions."},
  {id = "arrival", label = "Police need time to arrive", default = true, help = "In testing. After the call of a witness the stars come when the police do: soon in a busy street, later on an empty road. More than 250 metres away by then and unseen: no stars, but it is written down. Stars the game gives itself are left alone."},
  {id = "blood", label = "Blood makes officers curious", default = true, help = "With the Needs mod: an officer close by who sees blood on you for nine seconds comes after you."},
  {id = "surrender", label = "Stand still to give up", section = "When they are after you", default = true, help = "One or two stars, unarmed, on foot, still for three to five seconds near an officer: a fine instead of a fight. With the part Prison on you are asked: the fine or a short sentence. In testing."},
  {id = "gunpoint", label = "An officer tells you what to do", default = true, help = "In testing. You stand near an officer in a car or with a gun: out, gun away, stand still, one after the other. Run off, and a warning comes first. After it you resisted an arrest."},
  {id = "kneel", label = "On your knees when you give up", default = false, help = "In testing, and off because it still looks like a crouch. Stand still at gunpoint or give up, and you kneel with your hands at your head until you are cuffed. One step and you are up again. When the game does not play along, you stand with your hands up as before."},
  {id = "spiked", label = "Spike strips on your way", default = true, help = "In testing. At exactly three stars in a car, at most every six minutes. Two lights stand before it and a gap stays open beside it. Never for you without stars. Whoever drives over it has a flat tyre."},
  {id = "tackled", label = "Officers can bring you down", default = false, help = "In testing, off at first. One or two stars, you run without a gun, and an officer is right behind you: you go down for about five seconds, once in a pursuit and with a warning before. It costs no life. Then run on, or stand still and give up."},
  {id = "scene", label = "Arrest as a scene", default = true, help = "In testing. You give up or an officer takes hold of you: he cuffs you, and a patrol car takes you to the police station of Hamlet, in place of the game's own arrest screen. The fine or Prison's question comes there. Run, shoot or get out, and the stars are back. Needs the part City services and SETTINGS > Labs > experimental spawning; in a mission it is the game's arrest."},
  {id = "ride", label = "The ride to the station", options = {"The whole way", "A short part", "Skip it"}, default = 1, help = "A short part is 40 seconds of it, then the picture goes dark and you are there. One key skips the rest at any time."},
  {id = "hospital", label = "They wait at the hospital", default = true, help = "In testing. Shot down or dead with stars: once you are looked after, an officer arrests you. With Hospital and City services two of them stand behind you in there, lead you out and put you into the car in front of the house. Off: the hospital is the way out."},
  {id = "talk", label = "The officer talks", default = true, help = "A few words when you are cuffed, at the car and on the way."},
  {id = "measured", label = "No shots at the unarmed", default = false, help = "At one star officers are told to arrest you instead of shooting. An experiment: the game may tell them otherwise again."},
  {id = "clothes", label = "Other clothes shake them off", default = false, help = "In testing. One or two stars, no officer sees you for ten seconds, and you changed at least two pieces: they no longer know you. An officer who sees the new clothes looks for those."},
  {id = "uniform", label = "A police uniform fools them", default = false, help = "In testing. In a police or tactical uniform (ME, Uniforms) there are no routine checks, no stops for trifles, and blood does not bother them. Stand within five metres of an officer for eight seconds and they see through it: one star, until you change."},
  {id = "missions", label = "Also in missions", default = false},
  {id = "checkpoint", label = "Checkpoints at night", section = "On the beat", default = false, help = "In testing. Between 10 pm and 5 am two officers sometimes stand at the road ahead, with lamps you see from afar. Everybody is checked. Turn round before it and they look closer at you. Needs SETTINGS > Labs > experimental spawning."},
  {id = "others", label = "They also chase others", default = false, help = "In testing. An officer in a car goes after somebody else who drives much too fast, and stops them. When the game does not play along three times, it stops trying."},
  {id = "known", label = "The police remember you", section = "What they know", default = true, help = "In testing. Face, clothes, car, and whether a camera filmed you: they remember it when the stars are gone, for hours or for days, by what you did. An officer who sees you compares. Masked and not recognised: they only investigate. Severe matters take their time, and then a detective asks or they come to arrest you."},
  {id = "showknown", label = "Show what they know", default = true, help = "Four symbols in the Wanted widget, also without stars. Off for more realism: no symbols, no words about it here or in messages. The police know it all the same."},
  {id = "memory", label = "How long they remember", options = {"Half as long", "Normal", "Twice as long"}, default = 2, help = "Normal: a face one day after an offence, four after a crime and ten after a killing. Clothes half of that, a car a little longer."},
  {id = "detective", label = "A detective asks about open matters", section = "Questions", default = true, help = "In testing. A middle or severe matter that is open: from the next day on a detective comes up to you on foot and asks. What you say makes it stronger or weaker, or ends it. Once for each matter."},
  {id = "eyewitness", label = "Officers ask what you saw", default = true, help = "In testing. A fight, a car theft or a crash near you: an officer may ask what you saw, once a day at most. The truth helps, looking away costs nothing, a lie can be found out."},
  {id = "eyewitness_stay", label = "They ask you to wait", default = true, help = "In testing. When somebody points at you, the officer asks the others first: 15 seconds beside them. Walking off is a small matter."},
  {id = "incuffs", label = "They ask you in cuffs", default = true, help = "In testing. You wait for the patrol car, and the officer asks what happened. Say how it was, say nothing, ask for a lawyer or tell a story: it changes the fine, a story in both directions."},
  {id = "tone", label = "How strict life is", section = "Register", options = {"Relaxed", "Serious", "Strict"}, default = 1, help = "In testing. For all parts together, and each one can still differ. Relaxed: entries go twice as fast, offices by phone. Serious: normal times, appointments at the courthouse. Strict: everything takes twice as long."},
  {id = "stays", label = "How long entries stay", options = {"As the line above says", "Short", "Normal", "Long", "For ever"}, default = 1, help = "Normal: a small matter 7 days, an offence 12, a crime 30 days after the sentence. For ever: only an appeal, a pardon, sealing or a bribe takes a conviction away. It counts at once, for old entries, too."},
  {id = "knownface", label = "Officers know your face", default = true, help = "In testing. With a crime in the register an officer close by knows you after five seconds, with an open matter after ten. Only officers of the mods' own checks can act on it, never the game's own."},
}
cfg = page:settings(LIST, function(id) if id == "tone" then vh.store.set("tone_chosen", true) end if id == "tone" or id == "stays" then tellTone(); reg.say() end end)
-- Hardcore's rule book, event "rules" {step = 1 to 4, parts}: one step for all strict parts. It sets the rows as you would.
aft.rows = {}                                     -- setting -> its row: the settings follow each other, each heading is a row of its own
for _, e in ipairs(LIST) do if lastRow then lastRow = lastRow + (e.section and 2 or 1); aft.rows[e.id] = lastRow end end
if vh.store.get("ride_whole") == nil then         -- nobody wants the ride cut short (asked for on 2026-12-29); whoever sets it anew afterwards keeps that
  vh.store.set("ride_whole", true)
  if cfg.ride == 2 then
    cfg.ride = 1
    vh.store.set("cfg.ride", 1)
    if aft.rows.ride then page:set(aft.rows.ride, 1) end
  end
end
aft.rules = {{checks = 5, warn = 100, fines = 75}, {checks = 10, warn = 60, fines = 100}, {checks = 20, warn = 30, fines = 150}, {checks = 30, warn = 10, fines = 200}}
vh.on("rules", function(_, v)
  local step = type(v) == "table" and math.tointeger(v.step)
  if not step or not aft.rules[step] or type(v.parts) == "table" and v.parts[ID] == false then return end
  for id, value in pairs(aft.rules[step]) do
    cfg[id] = value
    vh.store.set("cfg." .. id, value)
    if aft.rows[id] then page:set(aft.rows[id], value) end
  end
  log(string.format("rule book, step %d: checks %d %%, a warning %d %%, fines %d %%", step, cfg.checks, cfg.warn, cfg.fines))
end)
function setTone(v)
  cfg.tone = v
  vh.store.set("cfg.tone", v)
  vh.store.set("tone_chosen", true)
  if aft.rows.tone then page:set(aft.rows.tone, v) end
  tellTone()
end
vh.on("tone", function(_, v)                      -- Record and court kept the register until now: what was chosen there stays
  if type(v) ~= "table" or v.from == ID or vh.store.get("tone_chosen", false) == true then return end
  local at = ({relaxed = 1, serious = 2, strict = 3})[v.value]
  if at and v.chosen then setTone(at) end
end)
-- An officer who stands near you for a while knows you. Once a day for each district.
local faceFor, faceAt, faceDay = 0, 0, {}
local function tickFace(now)
  if now < faceAt then return end
  faceAt = now + 1000
  if not cfg.knownface or uniformOn or carOf(me()) or inMission() then faceFor = 0 return end
  local worst, here = reg.visible(true), area()
  local need = worst and worst.grade == 3 and 5 or (book.open() > 0 or reg.known(here) > 0) and 10 or nil
  if not need or faceDay[here] == S.day() then faceFor = 0 return end
  local c = officer(me(), 10)
  faceFor = c and faceFor + 1 or 0
  if faceFor < need then return end
  faceFor, faceDay = 0, {[here] = S.day()}
  local face = beat and beat.officer(c)
  local said = worst and worst.grade == 3 and "I know your face, and I know your file. Hands where I see them" or book.open() > 0 and "Something of yours is still open. Settle it before somebody else asks" or "You again. Behave in my district"
  vh.note{kind = "info", title = face and "Officer " .. face.name or "An officer", text = said}
  if worst then suspectTill = now + 60000 end
  log("an officer knows your face in " .. here)
end
beat = load(vh.read_file("beat.lua"), "=beat")()(vh, {n = n, there = there, dead = dead, pos = pos, dist = dist, carOf = carOf, sees = sees, isCop = isCop, cfg = cfg, area = area, id = ID, log = log, free = free,
  cops = function() return cops end, limit = function() return vh.ticks() - roadLimitAt < 3000 and roadLimit or nil end, who = function() return book.who() or "you" end,
  busy = function() return stop ~= nil or others ~= nil or scene ~= nil or offer ~= nil or measuring.on() or wanted() > 0 end,
  pull = function(cop, why) pullOver(cop, {}, why) end, suspect = function(ms) suspectTill, checkedCar, calmUntil = vh.ticks() + ms, nil, 0 end}, S)
aft.known = load(vh.read_file("known.lua"), "=known")()(vh, {n = n, book = book, cfg = cfg, log = log, officer = officer, watching = watching, uniform = function() return uniformOn end, court = function() return vh.ticks() - courtAt < 15000 end,
  stars = function(level) vh.emit("police_called", {from = "police-supremacy"}) ownStar = vh.ticks() raise(level) end}, S)
book.fresh = aft.known.matter
aft.fines = load(vh.read_file("fines.lua"), "=fines")()(vh, {book = book, id = ID})
vh.on("laid_low", function(_, v) if type(v) == "table" and v.from ~= ID then aft.known.fade(v.hours) end end)      -- Homes: you hid until nobody looked for you any more
aft.call = load(vh.read_file("call.lua"), "=call")()(vh, {n = n, cfg = cfg, log = log, me = me, pos = pos, dist = dist, there = there, dead = dead, sees = sees, carOf = carOf, officer = officer, hush = HUSH, pay = hush, silence = silence,
  people = function() return people end, cops = function() return cops end, held = function() return held end, violent = function() return deed ~= nil and deed.rank >= 2 end, arrive = aft.arrive, charge = aft.written,
  again = function() checkedCar = nil end}, S)
for _, e in ipairs({"gave_up", "arrest_served"}) do vh.on(e, function() aft.known.caught() end) end
vh.on("custody", function(_, v) if type(v) == "table" and v.on == true then aft.known.caught() end end)
aft.detective = load(vh.read_file("detective.lua"), "=detective")()(vh, {n = n, book = book, cfg = cfg, log = log, known = aft.known, offend = offend, payFor = payFor, canPay = function(sum) return (vh.cash() or 0) >= sum or vh.bank ~= nil and (vh.bank() or 0) >= sum end,
  court = function() return vh.ticks() - courtAt < 15000 end, free = function(id, why) return reg.free(id, why) end}, S)
aft.eye = load(vh.read_file("eyewitness.lua"), "=eyewitness")()(vh, {cfg = cfg, log = log, who = function() return book.who() or "you" end, beat = function() return beat end,
  near = function(at, r) local best, d for _, c in ipairs(cops) do local f = there(c) and not dead(c) and not carOf(c) and free(c) and dist(pos(c), at) if f and f < r and (not d or f < d) then best, d = c, f end end return best end,
  busy = function() return wanted() > 0 or scene ~= nil or stop ~= nil or inMission() end,
  walked = function(r) offend("walking away from an officer", {grade = 1, seen = "officer", who = r.name, evidence = 70}) end,
  lied = function(r) local x = offend("a false statement", {grade = 1, seen = "officer", who = r.name, evidence = 80, fine = 250}) if x then collect(x) end end}, S)
aft.asked = load(vh.read_file("incuffs.lua"), "=incuffs")()(vh, {cfg = cfg, log = log, scene = function() return scene end, how = function() return aft.how end})
vh.every(1000, function() aft.asked.tick(vh.ticks()) end)
aft.gunpoint = load(vh.read_file("gunpoint.lua"), "=gunpoint")()(vh, {cfg = cfg, log = log, officer = officer, wanted = wanted, armed = function() return not UNARMED[vh.weapon(me())] end, since = function() return chaseFrom end,
  walks = walks, scene = function() return scene and scene.state end,
  busy = function() return scene ~= nil or stop ~= nil or offer ~= nil or others ~= nil or inMission() or aft.tackled.down(vh.ticks()) end, resisted = function() offend("resisting an arrest", {grade = 2, seen = "officer", evidence = 80}) end}, S)
vh.every(500, function() aft.gunpoint.tick(vh.ticks()) end)
aft.tackled = load(vh.read_file("tackled.lua"), "=tackled")()(vh, {cfg = cfg, log = log, wanted = wanted, armed = function() return not UNARMED[vh.weapon(me())] end, since = function() return chaseFrom end, nearest = aft.nearest,
  busy = function() return scene ~= nil or stop ~= nil or offer ~= nil or inMission() end}, S)
aft.spiked = load(vh.read_file("spiked.lua"), "=spiked")()(vh, {cfg = cfg, log = log, wanted = wanted, since = function() return chaseFrom end, busy = function() return scene ~= nil or stop ~= nil or offer ~= nil or inMission() end}, S)
vh.every(250, function() local now = vh.ticks() aft.tackled.tick(now) aft.spiked.tick(now) end)
function aft.turned()                             -- the other one of the two: their own record, and nothing of the old pursuit
  billedAt, fresh, chaseFrom, deed, charged, watched, taken = vh.ticks(), {}, nil, nil, nil, {}, {}
  aft.call.drop()
  aft.waits, aft.last, offer = nil, nil, nil       -- who waits at the hospital waits for the first one, and so does a question that is still open
  aft.detective.reset()
  reg.choose(nil)
  book.say()
  reg.say()
  log("the record of " .. book.who())
end
-- The game's own arrest, when it goes through (the picture goes dark, or you are set down elsewhere): they had you, you did not get away.
-- Without this they went on looking for you at once, and the next arrest cost another $15,000 (seen 2026-12-28). Others hear "game_arrested".
do
  local since, from, told
  vh.every(250, function()
    local ped, now = me(), vh.ticks()
    if not ped or dead(ped) then since = nil return end
    if n("PLAYER::IS_PLAYER_BEING_ARRESTED", ped, true) == true then
      if not since or now - since > 2000 then from, told = pos(ped), false end      -- a new one, not the same going on
      since = now
      aft.measure("arrested")
    end
    if not since then return end
    if now - since > 30000 then since = nil aft.measured() return end
    if not told and not (n("CAM::IS_SCREEN_FADING_OUT") == true or n("CAM::IS_SCREEN_FADED_OUT") == true or dist(pos(ped), from) > 100) then return end
    aft.known.caught()                            -- until half a minute after: the stars go a little later than the picture
    if not told then
      told = true
      log("the game arrested you: nobody looks for you any more")
      vh.emit("game_arrested", {from = ID})
    end
  end)
end
vh.every(1000, function()                         -- the day of the record, and the beat
  if measuring.on() or not me() or vh.paused() then return end
  aft.turn()
  if not inMission() then
    book.tick(not hasEconomy() or economy.late == true)
    if not stop and not scene and not offer and wanted() == 0 then ordersOut() end
  end
  if not inMission() then tickThefts() end
  beat.tick(vh.ticks())
  if not inMission() and reg.tick() then reg.say() end
  if wanted() == 0 and not stop and not scene and not offer then tickFace(vh.ticks()) end
  local busy = inMission() or wanted() > 0 or stop ~= nil or others ~= nil or scene ~= nil or offer ~= nil or held ~= nil or vh.ticks() - downAt < 3000
  aft.known.tick(vh.ticks(), wanted(), inMission() or stop ~= nil or others ~= nil or scene ~= nil or offer ~= nil or held ~= nil or vh.ticks() - downAt < 3000)
  aft.detective.tick(vh.ticks(), busy or aft.eye.on())
  aft.eye.tick(vh.ticks(), busy or aft.detective.on())
end)
vh.every(10000, function() if me() then reg.say(); tellTone(); reg.page(regPage) end end)
vh.after(3000, function() reg.lines(true); reg.askVouch(); vh.emit("tone_ask", {from = ID}) end)
page:section("Register")
if page.link then page:link("Register: what stands there, and what you can do", regPage) end
page:help("In testing. Notes, record and convictions with the days they have left, and the ways out: good conduct, a course, an appeal, sealing, a pardon.")
page:section("Measure the game's own police")
page:toggle("Measure (the mod only watches)", false, function(on) measuring.set(on) end)
page:help("Reads what the police, medics and people do by themselves and writes it to VINCOHook.log. Nothing is changed. Off after a restart.")
page:status("Running", function() local g = measuring.gauge() return g and string.format("%d:%02d min", g.seconds // 60, g.seconds % 60) or "off" end)
page:status("Crimes among people", function() local g = measuring.gauge() return g and g.count .. ", " .. g.close .. " near an officer" or "-" end)
page:status("Do officers step in", measuring.verdict)
page:status("Service vehicles seen", function() local g = measuring.gauge() return g and tostring(g.services) or "-" end)
page:action("Test: one arrest order", function()
  if not measuring.on() then return vh.notify("Police: switch Measure on first") end
  look()
  for _, p in ipairs(people) do
    local c = not dead(p) and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) and officer(p, 80, true)
    if c then
      measuring.gauge().order = {cop = c, ped = p, till = vh.ticks() + 20000}
      if carOf(c) then n("TASK::TASK_LEAVE_ANY_VEHICLE", c, 0, 0) end
      n("TASK::TASK_ARREST_PED", c, p)
      measuring.note("order: one TASK_ARREST_PED given, at " .. wanted() .. " stars")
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
page:action("Test: a detective comes now", function()
  local e = aft.detective.matter()
  if not e then return vh.notify("Police: there is no open matter from another day") end
  if not S.free() or carOf(me()) or not aft.detective.begin(e) then return vh.notify("Police: not now. Be on foot, without stars, and with nobody of the mods around") end
end)
page:help("Needs an open matter in your record that is a day old or more.")
page:action("Wipe the record", function() book.clear(); aft.known.wipe(); book.say(); vh.notify("Police: the record is empty") end)
page:action("Test: the nearest person is a criminal", function()
  if case then return vh.notify("Police: one case at a time") end
  look()
  for _, p in ipairs(people) do
    local c = not dead(p) and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) and officer(p, 80, true)
    if c then return openCase(p, "a test", c) end
  end
  vh.notify("Police: no officer or nobody near you")
end)
