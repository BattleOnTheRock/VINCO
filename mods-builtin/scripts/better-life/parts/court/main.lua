-- Record and court: what the police write down can end before a judge. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you
-- switch it on. First version, untested in game.
--   the way       a middle or severe offence, or the third small one within five days of the game, brings a summons by mail: in one or two
--                 days, between 9 and 16 h, at one of the two courthouses. Small ones cost the fine as before; you can appeal.
--   before it     hire a lawyer (law firms, or by phone), talk to the witness or pay them, make good the damage. In person your lawyer
--                 prepares one thing with you: the photo, the witness, the damage or an early date (lawyerTalk)
--   the hearing   four short questions at the entrance of the courthouse, about two minutes. The rooms inside have not been proven in the game.
--   the chance    of a conviction is a sum of plain numbers (law.lua), and it is shown with everything it is made of
--   the verdict   free (the fine comes back), a fine, community service (City jobs), probation, a driving ban, a course (Traffic rules) or
--                 prison (Prison). Event "verdict" {id, what, result, sum, days, minutes, after, killing}
--   severe        a crime, a killing, several dead or an officer: a few minutes of prison, a share of your money, and a probation that is
--                 the longer part of it (law.lua). Convicted again before it ends, you serve what was left over (my.rest)
--   afterwards    a verdict can be appealed within seven days, with a lawyer or new evidence; it can also get worse. Appointments of the
--                 register (register.lua: sealing, courses) are kept here, at the door
--   no crime      jury duty and small claims between you and others (civic.lua)
-- It needs nobody: it hears "offence" from whoever sends it. Police Supremacy keeps the record; while it says nothing for 15 s this part keeps
-- one of its own (record.lua) and answers "record_ask". Nothing the story makes you do counts.
-- Every stage can be cut short: bring the hearing forward for money, or let it be decided in writing.
-- Places: places.txt, "Open GTA 6 Map" and "GTA VI Landmarks Data" (gtadb.org), both CC BY 4.0 (its head says what was changed).

local ID = "court"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local V = load(vh.read_file("vouch.lua"), "=vouch")()(vh, ID)      -- bookings of the account
local L = load(vh.read_file("law.lua"), "=law")()
local cfg
local function n(name, ...) return vh.native(name, ...) end
local function log(...) vh.log("court: " .. string.format(...)) end
-- A law firm whose doors are open has the lawyer inside, else they stand in front (indoors.lua); the hearing stays at the entrance
local I = load(vh.read_file("inside.lua"), "=inside")()(vh, {n = n, log = function(text) log("%s", text) end})
local D = load(vh.read_file("indoors.lua"), "=indoors")()(vh, {S = S, I = I, log = function(text) log("%s", text) end})
local G = load(vh.read_file("house.lua"), "=house")()(vh, ID)      -- the court room of Shops and counters
local function say(text) vh.notify("Court: " .. text) end
local function area() return S.area() end
local function inMission() return vh.has("mission") and vh.mission() == true end
local function whoPlays()                         -- "jason", "lucia" or "you"; nil while nobody is there
  local ped = S.me()
  if not ped or ped == 0 then return nil end
  local name = tostring(vh.model_name(vh.model_key(ped) or 0) or ""):lower()
  return name:find("lucia", 1, true) and "lucia" or name:find("jason", 1, true) and "jason" or "you"
end
local function running(id) return vh.better ~= nil and vh.better.running ~= nil and vh.better.running(id) == true end

local places = {court = {}, law = {}, bail = {}}
for line in (vh.read_file("places.txt") or ""):gmatch("[^\r\n]+") do
  local kind, x, y, z, name = line:match("^(%l+)|([-%d.]+)|([-%d.]+)|([-%d.]+)|(.+)$")
  if kind and places[kind] then local l = places[kind]; l[#l + 1] = {x = tonumber(x), y = tonumber(y), z = tonumber(z), name = name} end
end
for i, q in ipairs(places.law) do D.add("law" .. i, q) q.id = "law" .. i end
-- The hall of the Anglin Courthouse is a room of the game you walk into from the street (seen 2026-12-30: floor, light, people, doors open). In there
-- you go to its information desk; outside the prompt stands before the house as ever, should the doors be shut one day.
for _, q in ipairs(places.court) do if q.name:find("Anglin", 1, true) then q.desk = {x = -695.4, y = 792.6, z = 4.4} end end
local function counterOf(q)                       -- where a matter of this courthouse is taken up, seen from where you are: place, radius
  local ped = S.me()
  local k = q.desk
  if k and ped and S.far(S.pos(ped), k) < 45 and math.abs(S.pos(ped).z - k.z) < 3 and (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped) or 0) ~= 0 then return k, 3 end
  return q, 18
end
local function nearest(kind)
  local p = S.me() and S.pos(S.me())
  local best, d
  for _, q in ipairs(places[kind]) do local far = p and S.far(p, q) or 0; if not d or far < d then best, d = q, far end end
  return best, d
end

-- ---------------------------------------------------------------- the record, when nobody else keeps it
local reg                                         -- register.lua: what the record means, while this part keeps it
local book = load(vh.read_file("record.lua"), "=record")()(vh, ID, {day = S.day, area = area, who = whoPlays, tell = function(what, e)
  if what == "probation" then say("your probation is over") elseif what == "clean" then if reg then reg.ended(e) end elseif what == "gone" and reg then reg.changed(e.id, e.what, "record", "gone", "its time is over") end
end, factor = function() return reg and reg.factor() or not reg and 1 or nil end, added = function(e) if reg then reg.written(e) end end, guilty = function(c) if reg then reg.guilty(c) end end})
local theirs, theirsAt = nil, -1e9                -- the last record of Police Supremacy
local heard                                       -- below: what they still have open
vh.on("record", function(_, v) if type(v) == "table" and v.from ~= ID then theirs, theirsAt = v, vh.ticks(); heard(v) end end)
local function mine() return vh.ticks() - theirsAt > 15000 end
local carriedAt = -1e9                            -- when it was last offered to Police Supremacy, below
local list_ = {}                                  -- the last "register", of whoever keeps it
vh.on("register", function(_, v) if type(v) == "table" then list_ = v end end)
local tone = "relaxed"                            -- the one choice for all parts, of whoever keeps the register
local function byPhone() return tone == "relaxed" end
vh.on("record_ask", function() if mine() then book.say() end end)
vh.on("record_set", function(_, v) if mine() then book.set(v) end end)
local function others(c)                          -- further matters of the last 20 days
  local count, today = 0, S.day()
  local list = mine() and book.list or theirs and type(theirs.last) == "table" and theirs.last or {}
  for _, e in ipairs(list) do if tostring(e.id) ~= c.id and not e.part and today - (tonumber(e.day) or today) < 20 then count = count + 1 end end
  return math.min(4, count)
end

local function often(c)                           -- the third offence within twelve days: before the judge it counts like a crime
  if c.grade ~= 2 or c.again then return nil end
  local count, today, list = 1, S.day(), mine() and book.list or theirs and type(theirs.last) == "table" and theirs.last or {}
  for _, e in ipairs(list) do if tostring(e.id) ~= c.id and not e.part and e.grade == 2 and today - (tonumber(e.day) or today) < 12 then count = count + 1 end end
  return count >= 3 or nil
end

-- ---------------------------------------------------------------- what is kept
local sentAt = -1e9                               -- when the last summons went out: the record hears it a moment later
local my, whose                                   -- each of the two has matters, a hearing and verdicts of their own
local function open(raw)
  my = type(raw) == "table" and raw or {}
  my.moved = nil
  my.matters = type(my.matters) == "table" and my.matters or {}        -- what could still come before the judge
  my.done = type(my.done) == "table" and my.done or {}                  -- the last verdicts: {what, result, day}
  my.debts = type(my.debts) == "table" and my.debts or {}               -- instalments: {sum, day}
  my.bribes = tonumber(my.bribes) or 0
  for _, k in ipairs{"juryNext", "nextClaim", "on"} do if my[k] ~= nil and math.type(my[k]) == nil then my[k] = nil end end      -- days: anything else is not one
  if type(my.rest) ~= "table" or not tonumber(my.rest.till) or not tonumber(my.rest.minutes) then my.rest = nil end
  if type(my.case) ~= "table" or type(my.case.id) ~= "string" or not tonumber(my.case.day) then my.case = nil end
end
open(nil)
local function save() if whose then vh.store.set("court_" .. whose, my) end end
-- Nobody played this one for some days of the game (the other one was played, or this part was off): whatever has a day waited as long.
-- A hearing nobody could go to is not missed, a claim nobody could answer is not lost. my.on: the last day they were there.
local function waited()
  local today = S.day()
  local away = tonumber(my.on) and today - my.on or 0
  my.on = today
  if away < 1 or away > 2000 then return 0 end   -- less than a day, or a clock that makes no sense
  if my.case then my.case.day, my.case.warned = my.case.day + away, nil end
  for _, d in ipairs(my.debts) do if tonumber(d.day) then d.day = d.day + away end end
  for _, m in ipairs(my.matters) do if tonumber(m.day) then m.day = m.day + away end end
  for _, c in ipairs(type(my.claims) == "table" and my.claims or {}) do if type(c) == "table" and tonumber(c.day) then c.day = c.day + away end end
  for _, k in ipairs({"jury", "after"}) do if type(my[k]) == "table" and tonumber(my[k].day) then my[k].day = my[k].day + away end end
  if tonumber(my.last) then my.last = my.last + away end
  if my.rest then my.rest.till, my.rest.from = my.rest.till + away, (tonumber(my.rest.from) or today) + away end
  return away
end
local leaves, comes                               -- below: what of the first one has to end, and what the other one needs
local function turn()                             -- somebody else is played now. True when it was another one before
  local now = whoPlays()
  if not now or now == whose then return false end
  local first = whose == nil
  if not first and leaves then leaves() end
  if not first then my.on = S.day(); save() end   -- from today on their days wait
  whose = now
  local raw = vh.store.get("court_" .. now, nil)
  if type(raw) ~= "table" then
    local old = vh.store.get("court", nil)        -- what both shared before: it goes to the one who is played first, once
    if type(old) == "table" and not old.moved then
      raw = {}
      for k, v in pairs(old) do raw[k] = v end
      old.moved = now
      vh.store.set("court", old)
    end
  end
  open(raw)
  local away = waited()
  save()
  if away > 0 then vh.log(string.format("court: %s was away for %d days: hearing, parts of a fine and claims waited", now, away)) end
  if not first and comes then comes() end
  return not first
end
turn()
-- Police Supremacy is there (again): what stands in the book of this part goes over into its register, once, for the one who is played.
-- It answers "record_carried", and only then is the book here empty. my.decided: verdicts it has not heard.
local function carry()
  if vh.ticks() - carriedAt < 20000 or not whose or book.who() ~= whose then return end
  local v = book.hand()
  if not v and not (my.decided and #my.decided > 0) then return end
  carriedAt = vh.ticks()
  v = v or {who = whose}
  vh.emit("record_carry", {from = ID, who = whose, list = v.list, convictions = v.convictions, probation = v.probation, reg = v.reg, decided = my.decided})
end
vh.on("record_carried", function(_, v)
  if type(v) ~= "table" or v.who ~= whose or book.who() ~= whose then return end
  log("handed over to %s: %d entries, %d convictions", tostring(v.from), #book.list, #book.book.convictions)
  book.clear()
  my.decided = nil
  save()
end)
local civic                                       -- civic.lua: jury duty and small claims
local hearing                                     -- the one that runs: {case, no, till, panel, at, ask, trial}
local spots = {}                                  -- the prompts: what -> id
local witness                                     -- the one who saw it, while they stand there

-- What is left over from a sentence while probation runs: my.rest = {id, what, minutes, share, from, till, waits}. A matter that happens
-- meanwhile takes a copy along, so a hearing after the last day still counts it. waits: Prison begins the probation when you are out again.
local P = {CAPS = {50000, 250000, 1000000}}
function P.now() local r = my.rest return r and S.day() < r.till and r or nil end
function P.copy() local r = P.now() return r and {id = r.id, minutes = r.minutes, share = tonumber(r.share) or 0.025, what = r.what} or nil end
function P.set(c, v, days, waits)
  local old, today = P.now(), S.day()
  my.rest = {id = c.id, what = c.what, minutes = v.rest.minutes, share = v.rest.share, from = today, till = today + days + (waits and 5 or 0), waits = waits or nil}
  if old then my.rest.minutes, my.rest.share, my.rest.till = math.max(old.minutes, v.rest.minutes), math.max(tonumber(old.share) or 0, v.rest.share), math.max(old.till, my.rest.till) end
end
function P.used(id)                               -- it is served once, whatever else took it along
  if my.rest and my.rest.id == id then my.rest = nil end
  for _, m in ipairs(my.matters) do if m.rest and m.rest.id == id then m.rest = nil end end
end
vh.on("record_set", function(_, v)               -- probation begins, or it is over: Prison says so
  local days = type(v) == "table" and v.from ~= ID and tonumber(v.probation)
  local r = days and my.rest
  if not r then return end
  if days > 0 then r.till, r.waits = math.max(S.day() + math.floor(days), r.waits and 0 or r.till), nil elseif not r.waits then my.rest = nil end
  save()
end)
function P.money() return (vh.cash() or 0) + (vh.bank() or 0) end
function P.amount(r) return L.amount(r, P.money(), S.cost, P.CAPS[cfg and cfg.cap or 2]) end

local TRAFFIC = {"speed", "driv", "light", "licence", "pavement", "traffic", "drunk", "wheel", "insur", "registered", "belt", "vehicle", "crossing"}
local function isTraffic(c)
  if c.from == "traffic-law" then return true end
  local t = c.what:lower()
  for _, w in ipairs(TRAFFIC) do if t:find(w, 1, true) then return true end end
  return false
end
local function chanceOf(c) c.others, c.often = others(c), often(c); return L.chance(c) end
local function courtOf(c) return places.court[c.court] or places.court[1] or {x = 0, y = 0, z = 0, name = "the court"} end
local function whenText(c)
  local days = c.day - S.day()
  return (days < 1 and "today" or days == 1 and "tomorrow" or "in " .. days .. " days") .. " at " .. c.hour .. ":00"
end
local function minutesLeft(c) return (c.day * 1440 + c.hour * 60 - S.minute()) end      -- on the game's clock
local function realMinutes(c) return math.max(0, math.floor(minutesLeft(c) * 123 / 1440 + 0.5)) end
local function about(n) return n <= 1 and "one real minute" or n .. " real minutes" end
local function letter(subject, text) vh.emit("mail", {from = ID, sender = "Court", subject = subject, text = text, app = "phone.docs", path = "d:" .. ID .. "|matter"}) end

-- ---------------------------------------------------------------- money
local econAt = -1e9
vh.on("economy", function(_, v) if type(v) == "table" then econAt = vh.ticks() end end)
local function hasEconomy() return vh.ticks() - econAt < 10000 end
local function canPay(sum) return (vh.cash() or 0) >= sum or (vh.bank() or 0) >= sum end
local function ledger(what) return (tostring(what or "the court"):gsub("^%l", string.upper)) end      -- as the account book writes it
local function pay(sum, what)                     -- a price: the wallet first, else the account. Answers also why not, when it was not the money
  sum = math.floor(sum)
  if sum < 1 then return true end
  if turn() then return false, "it was asked of the other one" end
  local ok, no = false, nil
  if (vh.cash() or 0) >= sum and sum <= 20000 then ok, no = vh.cash_take(sum, ledger(what))
  elseif (vh.bank() or 0) >= sum then ok, no = V.take(sum, ledger(what)) end
  if ok ~= true then return false, type(no) == "string" and no ~= "" and no or nil end
  vh.emit("expense", {from = ID, what = what or "the court", sum = sum, kind = "law", t = S.minute()})
  return true
end
local function unpaid(sum, no)                    -- the money is there and the booking was refused (save protection, the game): that is the reason then
  if no then return say("it was not paid: " .. no) end
  say("you do not have $" .. sum)
end
local function legal(sum, what)                   -- a lawyer: with Economy a bill, so that a legal insurance pays its part of it; else at once
  sum = math.floor(sum)
  if not hasEconomy() then return pay(sum, what) end
  if sum > 0 then vh.emit("bill", {from = "Law firm", what = what, amount = sum, kind = "legal", t = S.minute()}) end
  return true
end
local function canHire(sum) return hasEconomy() or canPay(sum) end
-- Your money back. Does neither the wallet nor the account take it (save protection, a game that is busy), it is owed and tried again
-- every ten seconds, also after the next start: what the court says comes back does come back.
local function hand(sum, what)
  local ok = sum <= 5000 and (vh.cash() or 0) + sum <= 20000 and vh.cash_add(sum, ledger(what)) or V.add(sum, ledger(what))
  if ok then vh.emit("untaxed", {from = ID, amount = sum, what = what, t = S.minute()}) end      -- your own money: no income, no tax
  return ok and true or false
end
local function give(sum, what)
  sum = math.floor(sum)
  if sum < 1 or hand(sum, what) then return end
  my.owed = type(my.owed) == "table" and my.owed or {}
  if #my.owed < 12 then my.owed[#my.owed + 1] = {sum = sum, what = what} end
  save()
  log("$%d (%s) could not be handed over: it is owed", sum, tostring(what))
end
local owedAt = 0
local function owedTick(now)
  if type(my.owed) ~= "table" or now - owedAt < 10000 then return end
  owedAt = now
  local o = my.owed[1]
  if type(o) == "table" and tonumber(o.sum) and not hand(math.floor(o.sum), o.what) then return end
  table.remove(my.owed, 1)
  if #my.owed == 0 then my.owed = nil end
  save()
end
local function fine(sum, what)                    -- a bill with Economy; else at once, as far as it goes. Answers what is missing
  if sum < 1 then return 0 end
  if hasEconomy() then vh.emit("bill", {from = "Court", what = what, amount = sum, kind = "fine", t = S.minute()}); return 0 end
  if pay(sum, what) then return 0 end
  for _ = 1, 6 do                                 -- the wallet gives $20,000 at a time
    local part = math.floor(math.min(sum, vh.cash() or 0, 20000))
    if part < 1 or not vh.cash_take(part, ledger(what)) then break end
    sum = sum - part
  end
  local rest = math.floor(math.min(sum, vh.bank() or 0))      -- and the account the rest of it
  if rest >= 1 and V.take(rest, ledger(what)) then sum = sum - rest end
  return sum
end

-- What a matter has cost already. m.asked: what somebody asked for, as a fine at once or as a bill; m.paid: what of it is paid. A matter
-- nobody asked money for has neither, whatever its fine says.
local function asked(m) return math.floor(tonumber(m.asked) or 0), math.floor(tonumber(m.paid) or 0) end
local function charged(m, v)                      -- from "offence" or "record_set": due is still open, paid was paid
  local due, part = tonumber(v.due), tonumber(v.paid)
  if not due and not part then return end
  due = math.max(0, math.floor(due or 0))
  m.paid = math.max(0, math.floor(part or (m.fine or 0) - due))
  m.asked = m.paid + due
end
local function each(id, fn) if my.case and my.case.id == id then fn(my.case) end for _, m in ipairs(my.matters) do if m.id == id then fn(m) end end end
vh.on("bill", function(_, v)                      -- with Economy: a fine that belongs to a matter
  if type(v) ~= "table" or v.offence == nil or not tonumber(v.amount) then return end
  each(tostring(v.offence), function(m) local _, paid = asked(m); m.asked = math.max(m.asked or 0, paid + math.floor(tonumber(v.amount))); m.paid = paid; save() end)
end)
vh.on("record_set", function(_, v)
  if type(v) ~= "table" or v.id == nil or v.state ~= "paid" and v.state ~= "open" then return end
  each(tostring(v.id), function(m)
    if tonumber(v.due) or tonumber(v.paid) then charged(m, v) elseif v.state == "paid" then local sum = asked(m); m.asked = sum > 0 and sum or m.fine or 0; m.paid = m.asked end
    save()
  end)
  for _, d in ipairs(my.done) do                  -- the bill was paid although the verdict had taken it back
    if v.state == "paid" and tostring(d.id) == tostring(v.id) and d.open then local sum = d.open; d.open = nil; save(); give(sum, "money back from the court") end
  end
end)
-- The fine of before is off: what was paid comes back, and a bill that is still open falls away. Answers the words for it, and what is open.
local function undo(c, why)
  local sum, paid = asked(c)
  local open = sum - paid
  give(paid, "money back from the court")
  if open > 0 then vh.emit("bill_drop", {from = ID, offence = c.id, amount = open, why = why}) end
  c.asked, c.paid = nil, nil
  return (paid > 0 and "Your $" .. paid .. " come back" or "") .. (open > 0 and (paid > 0 and ", and the" or "The") .. " open bill of $" .. open .. " falls away" or ""), open > 0 and open or nil
end

-- ---------------------------------------------------------------- the register, and what is no crime
local wallet, walletAt, guns, gunsAt = nil, -1e9, nil, -1e9
vh.on("licence", function(_, v) if type(v) == "table" then wallet, walletAt = v, vh.ticks() end end)
vh.on("gun_law", function(_, v) if type(v) == "table" then guns, gunsAt = v, vh.ticks() end end)
local setTone
local function own(what, e)                       -- a matter of the register itself, told to the others as every offence is
  vh.emit("offence", {id = ID .. ":" .. what .. ":" .. S.minute(), from = "register", what = what, grade = e.grade, seen = e.seen, evidence = e.evidence, fine = 0, area = area(), day = S.day()})
end
reg = load(vh.read_file("register.lua"), "=register")()(vh, ID, book, {S = S, cfg = function() return {tone = cfg and cfg.tone or 1, stays = cfg and cfg.stays or 1} end, running = running,
  wallet = function() return vh.ticks() - walletAt < 25000 and wallet or nil end, guns = function() return vh.ticks() - gunsAt < 25000 and guns or nil end, pay = pay, offend = own, economy = function() return false end,
  court = function() return true end, chosen = function() return vh.store.get("tone_chosen", false) == true end, setTone = function(v) setTone(v) end, payFine = function() end})
S.W = load(vh.read_file("window.lua"), "=window")()(vh)      -- questions as windows; in S, for this file has no room for one more local
civic = load(vh.read_file("civic.lua"), "=civic")()(vh, {S = S, W = S.W, my = function() return my end, save = save, say = say, log = log, give = give, fine = fine, pay = pay, unpaid = unpaid, canPay = canPay, letter = letter, byPhone = byPhone, shut = function() return reg.shut() end,
  clean = function() return (tonumber(list_.convictions) or 0) == 0 and (tonumber(list_.open) or 0) == 0 and not my.case end, cfg = function() return cfg or {} end, at = function() local _, d = nearest("court") return d ~= nil and d < 60 end})
vh.on("claim", function(_, v) if type(v) == "table" and v.from ~= ID and type(v.what) == "string" and tonumber(v.sum) and not inMission() then turn(); civic.add(v) end end)
vh.on("job_over", function(_, v) if type(v) == "table" and not inMission() then turn(); civic.jobOver(v); if v.good == true and (tonumber(v.pay) or 0) > 0 and mine() then reg.worked() end end end)
vh.on("course_done", function(_, v) if type(v) == "table" and mine() then reg.coursed(v.id or "drive"); if v.id ~= nil and v.id ~= "drive" then return end for _, c in ipairs(book.book.convictions) do for _, w in ipairs(reg.ways(c.id)) do if w.act == "course" and w.text == "A driving course" then reg.course(c.id, "drive") return end end end end end)
vh.on("register_ask", function() if mine() then reg.say() end end)
vh.on("may_ask", function(_, v) if mine() then reg.onMay(v) end end)
vh.on("vouch", function(_, v) if mine() then reg.onVouch(v) end end)
vh.on("tone_ask", function() if mine() then vh.emit("tone", {value = reg.tone(), from = ID, chosen = vh.store.get("tone_chosen", false) == true}) end end)
vh.on("tone", function(_, v)                      -- what was chosen with Police Supremacy holds here as well
  if type(v) ~= "table" then return end
  local at = ({relaxed = 1, serious = 2, strict = 3})[v.value]
  if not at then return end
  tone = v.value
  if v.from ~= ID and v.chosen and cfg and cfg.tone ~= at then setTone(at, true) end
end)
vh.on("register_do", function(_, v)               -- the same as in Police Supremacy
  if type(v) ~= "table" or not mine() then return end
  local id = v.id ~= nil and tostring(v.id) or nil
  local c = id and book.conviction(id)
  if v.act == "report" then reg.report() elseif v.act == "breach" then reg.breach() elseif v.act == "note" and type(v.what) == "string" then reg.note(v.what, type(v.area) == "string" and v.area or nil)
  elseif v.act == "clear" and id then reg.free(id, type(v.why) == "string" and v.why or "the court cleared it")
  elseif v.act == "appealed" and c then c.appealed = true; book.save()
  elseif v.act == "harder" and c and not c.worst then c.base = math.min(60, math.ceil(c.base * 1.25)); reg.shorter(c, "the appeal made it worse")
  elseif (v.act == "session" or v.act == "judge") and id then local ok, why = reg.go(v.act, id); if not ok and why then say(why) end end
  reg.say()
end)

-- ---------------------------------------------------------------- the summons
local function summon(m, how)                     -- how: "appeal", "soon" or nil
  local today, hour = S.day(), S.hour()
  local _, d1 = nearest("court")
  local place = 1
  for i, q in ipairs(places.court) do local p = S.me() and S.pos(S.me()); if p and d1 and math.abs(S.far(p, q) - d1) < 1 then place = i end end
  local c = {id = tostring(m.id), what = m.what, grade = m.grade, seen = m.seen, against = m.against, fine = m.fine, asked = m.asked, paid = m.paid, from = m.from, who = m.who, area = m.area, at = m.at, since = m.day, confessed = m.confessed, found = m.found, appeal = how == "appeal" or nil, violent = m.violent, worst = m.worst, dead = m.dead, rest = m.rest, gun = m.gun, own = m.own,
             court = place, lawyer = 0, day = today + math.random(1, 2), hour = math.random(9, 16)}
  my.case, my.last = c, today
  sentAt = vh.ticks()
  for i = #my.matters, 1, -1 do if my.matters[i].id == c.id then table.remove(my.matters, i) end end
  save()
  vh.emit("record_set", {id = c.id, state = "court"})
  if mine() then book.set{id = c.id, state = "court"} end
  local q = courtOf(c)
  S.date("hearing", "Hearing: " .. c.what, c.day, c.hour, q)
  letter(c.appeal and "Your appeal" or "Summons", "The matter: " .. c.what .. ". The hearing is " .. whenText(c) .. ", " .. q.name .. ". Be there in time. You can hire a lawyer, talk to the witness or pay the damage before.")
  vh.note{kind = "alarm", title = "Court", text = "You have a hearing " .. whenText(c) .. ". Everything about it is in Documents on your phone"}
  log("summons: %s, grade %d, seen by %s, chance %d %%, day %d hour %d at %s", c.what, c.grade, tostring(c.seen), (chanceOf(c)), c.day, c.hour, q.name)
  return c
end
local starsAt = -1e9                              -- when they were last after you: a pursuit is one matter, and only its end says which
local chaseFrom, fresh = nil, {}                  -- while this part keeps the record it puts a pursuit together itself; fresh: id -> when it was written down
local function pursuit(now, level)
  if level > 0 then chaseFrom = chaseFrom or now return end
  if not chaseFrom or now - starsAt < 5000 then
    if not chaseFrom then for id, at in pairs(fresh) do if now - at > 30000 then fresh[id] = nil end end end
    return
  end
  local ids = {}
  for id, at in pairs(fresh) do if at >= chaseFrom - 30000 then ids[id] = true end end
  chaseFrom = nil
  if not mine() then return end                    -- Police Supremacy does it
  local top, gone = book.merge(ids)
  for _, id in ipairs(gone) do vh.emit("record_set", {id = id, state = "closed"}) end
  if #gone > 0 then log("one pursuit, one matter: %s, and %d more in it", top.what, #gone) end
end
local held = {at = -1e9}                          -- what the police still investigate: no court hears of it before they are done ("under_investigation")
vh.on("under_investigation", function(_, v)
  if type(v) ~= "table" or type(v.ids) ~= "table" or v.who ~= nil and whose ~= nil and v.who ~= whose then return end
  held = {at = vh.ticks()}
  for _, id in ipairs(v.ids) do held[tostring(id)] = true end
end)
local function waits(m) return held[m.id] == true and vh.ticks() - held.at < 20000 end
local function choose()                           -- which matter comes next: the heaviest; or nothing yet
  if my.case or not cfg.summons or my.last and S.day() - my.last < 2 or vh.ticks() - starsAt < 8000 then return end
  local today, best, small = S.day(), nil, 0
  for _, m in ipairs(my.matters) do
    if m.grade >= 2 and (not best or m.grade * 10 + L.level(m) > best.grade * 10 + L.level(best)) and not waits(m) then best = m end
    if m.grade == 1 and today - m.day < 5 then small = small + 1 end
  end
  if not best and small >= 3 then for i = #my.matters, 1, -1 do if not waits(my.matters[i]) then best = my.matters[i] end end end      -- the newest
  if best then return summon(best) end
end
local function worse(m, v)                        -- the same matter with a heavier charge
  local grade = math.min(3, math.floor(tonumber(v.grade) or 1))
  if grade < m.grade or v.what:sub(1, 90) == m.what then return end
  m.what, m.grade, m.violent = v.what:sub(1, 90), grade, v.violent == true or m.violent
  m.dead = v.dead == true or m.dead
  m.worst, m.gun, m.own = v.worst == true or m.worst, v.gun == true or m.gun, v.own == true or nil
  save()
end
vh.on("offence", function(_, v)
  if type(v) ~= "table" or type(v.what) ~= "string" or v.from == ID or inMission() then return end
  turn()
  if civic then civic.offence(v) end
  if v.settled then return end                    -- paid at once: you gave yourself up
  local id = tostring(v.id or "x" .. vh.ticks())
  if my.case and my.case.id == id then return worse(my.case, v) end
  for _, m in ipairs(my.matters) do if m.id == id then return worse(m, v) end end
  local p = S.me() and S.pos(S.me())
  local m = {id = id, from = tostring(v.from), what = v.what:sub(1, 90), grade = math.max(1, math.min(3, math.floor(tonumber(v.grade) or 1))), seen = L.BASE[v.seen] and v.seen or "nobody", against = v.photo == true or nil,
             who = v.who and tostring(v.who) or nil, fine = math.max(0, math.floor(tonumber(v.fine) or 0)), area = type(v.area) == "string" and v.area or area(), day = tonumber(v.day) or S.day(), violent = v.violent == true or nil, worst = v.worst == true or nil, gun = v.gun == true or nil, own = v.own == true or nil, dead = v.dead == true or nil, rest = P.copy(),
             at = p and {x = math.floor(p.x), y = math.floor(p.y), z = math.floor(p.z)} or nil}
  charged(m, v)
  table.insert(my.matters, 1, m)
  while #my.matters > 20 do table.remove(my.matters) end
  fresh[m.id] = vh.ticks()
  if mine() then book.add{id = m.id, from = m.from, what = m.what, grade = m.grade, seen = m.seen, who = m.who, fine = m.fine, area = m.area, day = m.day, due = tonumber(v.due), state = tonumber(v.due) and (tonumber(v.due) >= 1 and "open" or "paid") or m.grade > 1 and "open" or "paid", worst = m.worst, dead = m.dead, gun = m.gun, own = m.own} end
  save()
end)
vh.on("record_set", function(_, v)                -- a detective spoke with you: what you said counts here
  if type(v) ~= "table" or v.id == nil or v.state ~= nil or not (v.confessed or tonumber(v.found)) then return end
  local function heard(m) m.confessed, m.found = v.confessed == true or m.confessed, tonumber(v.found) or m.found end
  if (v.who == "jason" or v.who == "lucia") and v.who ~= whose then      -- the traces of the one who is not played now: into their own book
    local t = vh.store.get("court_" .. v.who, nil)
    if type(t) ~= "table" then return end
    local id, met = tostring(v.id), false
    for _, m in ipairs(type(t.matters) == "table" and t.matters or {}) do if type(m) == "table" and m.id == id then heard(m) met = true end end
    if type(t.case) == "table" and t.case.id == id then heard(t.case) met = true end
    if met then vh.store.set("court_" .. v.who, t) end
    return
  end
  each(tostring(v.id), heard)
  save()
end)
vh.on("record_set", function(_, v)                -- settled elsewhere: you gave yourself up, or served it
  if type(v) ~= "table" or v.id == nil or v.state ~= "closed" then return end
  for i = #my.matters, 1, -1 do if my.matters[i].id == tostring(v.id) then table.remove(my.matters, i); save() end end
  if my.case and my.case.id == tostring(v.id) and not my.case.again and not hearing then      -- it went into a heavier matter of the same pursuit
    my.case = nil
    save()
    S.undate("hearing")
    log("the hearing is off: settled with another matter")
  end
end)
-- What is open in the record and not here: from before this part was switched on, or too old for the list. It gets its day in court.
local function adopt(list)
  if not cfg or not cfg.summons or type(list) ~= "table" then return end
  local new = false
  for _, e in ipairs(list) do
    local id = type(e) == "table" and type(e.what) == "string" and e.id ~= nil and tostring(e.id)
    local known = not id or my.case and my.case.id == id
    for _, m in ipairs(my.matters) do known = known or m.id == id end
    for _, d in ipairs(my.done) do known = known or d.id == id end
    if not known and #my.matters < 20 then
      new = true
      my.matters[#my.matters + 1] = {id = id, from = tostring(e.from), what = e.what:sub(1, 90), grade = math.max(1, math.min(3, math.floor(tonumber(e.grade) or 1))), seen = L.BASE[e.seen] and e.seen or "nobody",
        who = e.who and tostring(e.who) or nil, fine = math.max(0, math.floor(tonumber(e.fine) or 0)), area = type(e.area) == "string" and e.area or area(), day = S.day(), violent = e.violent == true or nil, worst = e.worst == true or nil, dead = e.dead == true or nil, gun = e.gun == true or nil, own = e.own == true or nil}
      log("taken over from the record: %s", e.what)
    end
  end
  if new then save() end
end
local decidedAt = -1e9
function heard(v)
  if v.who ~= nil and whose ~= nil and v.who ~= whose then return end
  carry()
  for _, id in ipairs(type(v.court) == "table" and vh.ticks() - math.max(sentAt, decidedAt) > 10000 and not hearing and v.court or {}) do      -- it waits there for a hearing nobody has here
    id = tostring(id)
    if not (my.case and my.case.id == id) then
      local over = false
      for _, d in ipairs(my.done) do over = over or tostring(d.id) == id end
      vh.emit("record_set", {id = id, state = over and "closed" or "open"})
      log("%s waits for a hearing that is not there: %s", id, over and "closed" or "open again")
    end
  end
  adopt(v.waiting)
  local c = my.case
  if not c or c.again or hearing then return end
  for _, e in ipairs(type(v.last) == "table" and v.last or {}) do      -- a sum to pay, paid or closed while this part was off: no hearing any more
    if tostring(e.id) == c.id and e.state ~= "court" and vh.ticks() - sentAt > 10000 then
      my.case = nil
      save()
      S.undate("hearing")
      say("the matter is settled. There is no hearing")
      log("settled elsewhere: %s", c.what)
      return
    end
  end
end
local function ownOpen()                          -- while this part keeps the record itself
  local out = {}
  for _, e in ipairs(book.list) do if e.state == "open" and e.due == 0 then out[#out + 1] = {id = e.id, from = e.from, what = e.what, grade = e.grade, seen = e.seen, who = e.who, fine = e.fine, area = e.area, violent = book.violent(e), worst = e.worst, dead = e.dead, gun = e.gun, own = e.own} end end
  return out
end
local function noSummons()                        -- "Summons to court" is off and nobody else keeps the record: a fine, and it is done
  for _, e in ipairs(book.order(function(sum) return S.cost(sum) end)) do
    if not (my.case and my.case.id == e.id) then
      local sum = e.due
      e.due, e.state = 0, "paid"
      book.settled(e)
      local missing = fine(sum, e.what)
      if missing > 0 then my.debts[#my.debts + 1] = {sum = missing, day = S.day() + 1, what = e.what} end
      if book.violent(e) then vh.emit("licence_set", {suspend = 10, kind = "gun", why = e.what}) end
      letter("Penalty order", "The matter: " .. e.what .. ". It does not go before a judge. You pay $" .. sum .. ", and it is closed.")
      say("a penalty order of $" .. sum .. " for " .. e.what)
    else e.due, e.state = 0, "court" end          -- your own appeal still runs
  end
  book.save()
  save()
end
local function appealable()                       -- the newest small one of the last seven days that cost something
  for _, m in ipairs(my.matters) do if m.fine > 0 and S.day() - m.day < 7 then return m end end
end
local function appeal()
  if my.case then return say("one matter at a time") end
  local m = appealable()
  if not m then return say("there is no fine to appeal against") end
  summon(m, "appeal")
end

-- After a verdict: once more before a judge, with something new. What was served stays served.
local function again(id, what, grade)
  if my.case then return say("one matter at a time") end
  local d
  for _, x in ipairs(my.done) do if tostring(x.id) == id then d = x end end
  local fee, good, top = S.cost(1500), S.cost(1500) + S.cost(L.PRICE[1]), S.cost(1500) + S.cost(L.PRICE[2])
  local function why(sum) return not canPay(hasEconomy() and fee or sum) and "Not enough money" or nil end      -- with Economy the lawyer sends a bill
  local proof = running("planner") or d and d.photo
  local seen = d and d.seen or "officer"
  vh.talk{name = "Lucretia Law Group", text = "An appeal: " .. what .. ". It needs something new, and it can also get worse. What do we have?", seconds = 60, options = {
    {id = "1", text = "A good lawyer", right = "$" .. good, why = why(good)}, {id = "2", text = "A top lawyer", right = "$" .. top, why = why(top)},
    {id = "0", text = "New evidence: your diary or a photo", right = "$" .. fee, why = not proof and "You have neither" or not canPay(fee) and "Not enough money" or nil}, {id = "no", text = "Let it be"}},
    on_answer = function(answer)
      local lawyer = tonumber(answer)
      local all = ({[0] = fee, good, top})[lawyer]
      if not all or my.case then return end
      local first = hasEconomy() and lawyer > 0 and fee or all      -- with Economy the lawyer is a bill
      local paid, no = pay(first, "an appeal")
      if not paid then return unpaid(first, no) end
      if first ~= all then legal(all - fee, "a lawyer for an appeal") end
      local _, d1 = nearest("court")
      local place, p = 1, S.me() and S.pos(S.me())
      for i, q in ipairs(places.court) do if p and d1 and math.abs(S.far(p, q) - d1) < 1 then place = i end end
      local c = {id = id, what = what, grade = math.max(1, math.min(3, math.floor(tonumber(grade) or 2))), seen = seen, fine = 0, area = area(), court = place, lawyer = lawyer, damage = d and d.damage or nil, again = true, witness = lawyer == 0 and "persuaded" or nil,
                 day = S.day() + 1, hour = math.random(9, 16)}
      my.case = c
      save()
      vh.emit("register_do", {act = "appealed", id = id, from = ID})
      S.date("hearing", "Appeal: " .. c.what, c.day, c.hour, courtOf(c))
      letter("Your appeal", "The matter: " .. c.what .. ". It is heard again " .. whenText(c) .. ", " .. courtOf(c).name .. ". What you served or paid stays served.")
      log("appeal against a verdict: %s, chance %d %%", what, (chanceOf(c)))
    end}
end
vh.on("appeal_ask", function(_, v) if type(v) == "table" and v.id ~= nil and type(v.what) == "string" and not inMission() then again(tostring(v.id), v.what:sub(1, 90), v.grade) end end)

-- ---------------------------------------------------------------- preparing
local function hire(kind)
  local c = my.case
  if not c then return say("you have no hearing") end
  if c.lawyer >= kind then return say("you have that lawyer already") end
  local price = S.cost(L.PRICE[kind])
  local paid, no = legal(price, kind == 2 and "a top lawyer" or "a good lawyer")
  if not paid then return unpaid(price, no) end
  c.lawyer = kind
  save()
  vh.note{kind = "receipt", title = "Law firm", text = kind == 2 and "A top lawyer takes your matter" or "A good lawyer takes your matter", amount = "$" .. price}
  log("lawyer %d hired, chance now %d %%", kind, (chanceOf(c)))
end
local function plain(sum) return math.floor((tonumber(sum) or 0) * 1000 / math.max(1, S.cost(1000)) + 0.5) end      -- a sum of here, before prices were weighed
local function damageSum(c) return S.cost(math.max(200, math.floor((c.fine > 0 and plain(c.fine) or L.SUM[c.grade]) / 2))) end
local function makeGood(less)
  local c = my.case
  if not c then return say("you have no hearing") end
  if c.damage then return say("the damage is paid already") end
  local sum = less or damageSum(c)
  local paid, no = pay(sum, "the damage")
  if not paid then return unpaid(sum, no) end
  c.damage = true
  save()
  vh.note{kind = "receipt", title = "Court", text = "The damage is paid", amount = "$" .. sum}
  return true
end
local function notes()                            -- a photo or the diary against the photo that shows you
  local c = my.case
  if not c then return say("you have no hearing") end
  if not c.against then return say("there is no photo against you") end
  if not (c.photo or running("planner")) then return say("take a photo at the place with Photo mode, or keep a diary with Planner") end
  c.against, c.notes = nil, true
  save()
  say("your evidence is in the file. The photo of you counts no more")
end
vh.on("photo_on", function()                      -- Photo mode at the place where it happened
  local c, p = my.case, S.me() and S.pos(S.me())
  if c and c.at and p and not c.photo and S.far(p, c.at) < 60 then c.photo = true; save(); say("a photo of the place. You can use it as evidence") end
end)
-- Somebody who knows you speaks for you: the question every part with people answers ("vouch_ask", "vouch"), here for the hearing itself
-- and not only for a pardon. One is enough, and somebody who would speak against you is not asked twice. In testing.
local speaking                                    -- the open question: {id, name, against}
vh.on("vouch", function(_, v)
  local a = speaking
  if not a or type(v) ~= "table" or v.id ~= a.id or type(v.list) ~= "table" then return end
  for _, p in ipairs(v.list) do
    if type(p) == "table" and type(p.name) == "string" and (tonumber(p.trust) or 100) >= 50 then
      if p.against then a.against = true elseif not a.name then a.name = p.name:sub(1, 40) end
    end
  end
end)
local function speak()
  local c = my.case
  if not c then return say("you have no hearing") end
  if c.speaks then return say("somebody speaks for you already: " .. c.speaks) end
  if speaking then return end
  local a = {id = ID .. ":speak:" .. vh.ticks()}
  speaking = a
  vh.emit("vouch_ask", {id = a.id, ["for"] = "a hearing", n = 1})
  vh.after(600, function()
    if speaking == a then speaking = nil end
    if my.case ~= c or c.speaks then return end
    if not a.name then return say(a.against and "who knows you would not speak well of you. Leave it" or "nobody knows you well enough to speak for you. Friends, neighbours and people you work for do") end
    c.speaks = a.name
    save()
    say("at the hearing somebody speaks for you: " .. a.name)
    log("%s speaks for you, chance now %d %%", a.name, (chanceOf(c)))
  end)
end
local function witnessName(c) return c.who and c.who:sub(1, 30) or "The witness" end
local function talkToWitness(q)
  local c = my.case
  if not c or c.witness then return end
  local price = S.cost(400 * c.grade)
  local calm = 45 + (c.damage and 15 or 0) - 10 * c.others
  vh.talk{ped = q.ped, name = witnessName(c), text = "You again. I know what I saw. What do you want?", seconds = 40, options = {
    {id = "ask", text = "Ask them to think again", right = math.max(5, calm) .. " %"},
    {id = "pay", text = "Pay them to forget it", right = "$" .. price, danger = true, why = not canPay(price) and "Not enough money" or nil},
    {id = "go", text = "Leave them alone"}},
    on_answer = function(id)
      if my.case ~= c or c.witness then return end
      if id == "ask" then
        c.witness = math.random(100) <= math.max(5, calm) and "persuaded" or "refused"
        say(c.witness == "persuaded" and "the witness is not so sure any more" or "the witness stays with it")
      elseif id == "pay" then
        local paid, no = pay(price, "a witness")
        if not paid then return unpaid(price, no) end
        my.bribes = my.bribes + 1
        c.witness = my.bribes % 3 == 0 and "blown" or "bribed"        -- every third time it comes out
        if c.witness == "blown" then
          vh.emit("offence", {id = ID .. ":" .. S.minute(), from = ID, what = "bribing a witness", grade = 2, seen = "witness", evidence = 50, who = c.who, fine = 0, area = area(), day = S.day()})
          if mine() then book.add{what = "bribing a witness", grade = 2, seen = "witness", state = "open"} end
          say("the bribe came out. It is in your record now")
        else say("the witness did not see anything") end
      else return end
      save()
      log("witness: %s, chance now %d %%", c.witness, (chanceOf(c)))
      vh.after(1500, function() S.leave(q, "done") end)
    end}
end
local PEOPLE = {"a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_streetwear_casual_mixed_mid_00"}
local bringing = false
local function tickWitness()                      -- the witness stands near the place where it happened, while you are close
  local c = my.case
  if witness and witness.over then witness = nil end
  if not c or c.witness or c.seen ~= "witness" or not c.at then if witness then S.leave(witness, "done"); witness = nil end return end
  if witness or bringing or not S.free() then return end
  local p = S.pos(S.me())
  local d = S.far(p, c.at)
  if d > 95 or d < 25 or S.room() < 1 then return end
  bringing = true
  vh.after(50, function()
    bringing = false
    if my.case ~= c or witness then return end
    local r, deg = vh.road_near(c.at, 100)
    local at = c.at
    if r then at = S.beside(r, nil, deg, 6) end      -- on the pavement
    local q, why = S.person{model = PEOPLE, at = at, pose = "phone", name = "Witness", text = "Talk to the witness", on_use = talkToWitness, gone = function() witness = nil end}
    witness = q
    log("witness at %.0f, %.0f: %s", at.x, at.y, q and "there" or tostring(why))
  end)
end
local function guide(q, name) if q then vh.emit("guide_to", {name = name or q.name, x = q.x, y = q.y, z = q.z, from = ID}); vh.notify("Court: the way to " .. (name or q.name) .. " is on the map, with Map markers on") end end
local forward                                     -- below
local function forwardPrice() return S.cost(500) end

-- ---------------------------------------------------------------- the verdict
local RESULT = {upheld = "the verdict stands", harder = "a harder verdict", free = "not guilty", fine = "a fine", community = "community service", probation = "probation", driving_ban = "a driving ban", course = "a driving course", prison = "prison"}
-- A fine of the court, in up to three parts. Answers the words for it, and the days of work when the money is not there.
function P.fine(c, v)
  local before = asked(c)                         -- charged when it happened: that is a part of it, never a second fine
  local rest, parts = math.max(0, v.sum - before), v.parts or 1
  if rest < parts then parts = 1 end
  local part = math.floor(rest / parts)
  local older = #my.debts                         -- the parts of other matters: they stay whatever comes of this one
  for i = 2, parts do my.debts[#my.debts + 1] = {sum = i == 2 and rest - part * (parts - 1) or part, day = S.day() + i - 1, what = c.what} end
  local missing = fine(part, c.what)
  if v.sum < before then give(before - v.sum, "money back from the court") end
  local text = "A fine of $" .. v.sum .. (before < 1 and "" or v.sum < before and ". You were charged $" .. before .. " before, so $" .. before - v.sum .. " come back" or rest < 1 and ". That is what you were charged before, nothing is added" or ". You were charged $" .. before .. " of it before, so $" .. rest .. " are left")
    .. (parts > 1 and ", in three parts" or "")
  if missing < 1 then return text end
  for i = #my.debts, older + 1, -1 do table.remove(my.debts, i) end
  return text .. ". You cannot pay it, so you work for it", math.max(2, math.min(8, math.ceil((missing + rest - part) / 200)))
end
local function carryOut(c, v)                     -- what follows; answers the words for it
  local words, fined, days = {}, false, nil
  if v.result == "free" then
    local back
    back, v.open = undo(c, "not guilty")
    return "Not guilty" .. (back ~= "" and ". " .. back or "")
  end
  local list = {v}
  for _, r in ipairs(v.also or {}) do list[#list + 1] = r end
  for _, r in ipairs(list) do fined = fined or r.result == "fine" end
  if v.called then P.used(c.rest.id) end          -- before what this one leaves over
  for _, r in ipairs(list) do
    if r.result == "fine" then words[#words + 1], days = P.fine(c, r)
    elseif r.result == "community" then words[#words + 1] = "Community service: " .. r.days .. " calls of City jobs without pay"
    elseif r.result == "probation" then words[#words + 1] = "Probation for " .. r.days .. " days of the game"
    elseif r.result == "driving_ban" then
      vh.emit("licence_set", {suspend = r.days, kind = "car", why = c.what})
      words[#words + 1] = "You may not drive for " .. r.days .. " days of the game"
    elseif r.result == "course" then words[#words + 1] = "A driving course within " .. r.days .. " days, at the driving school or with Traffic rules"
    else words[#words + 1] = "Prison for " .. r.minutes .. " minutes" end
    if r.result == "probation" then
      r.days = math.max(r.days, mine() and book.probation() or not mine() and theirs and tonumber(theirs.probation) or 0)      -- a short one never ends a long one
      vh.emit("record_set", {probation = r.days, from = ID})
      if mine() then book.set{probation = r.days} end
      if v.rest then P.set(c, v, r.days) end
    end
  end
  if days then v.also = v.also or {}; v.also[#v.also + 1] = {result = "community", days = days} end
  if v.after then
    words[#words + 1] = "Afterwards probation for " .. v.after .. " days of the game"
    P.set(c, v, v.after, true)
  end
  if v.called then words[#words + 1] = "You were on probation: the rest of the last sentence is in it" end
  if v.rest then words[#words + 1] = "Convicted again before it is over, you serve " .. (running("prison") and my.rest.minutes .. " minutes more" or "the rest as a second fine") end
  if not fined then                               -- instead of the fine, not on top of it
    local back
    back, v.open = undo(c, "another sentence instead")
    if back ~= "" then words[#words + 1] = back end
  end
  local text = "Guilty. " .. table.concat(words, ". ")
  if c.violent or book.violent(c) then
    local days = c.grade == 3 and 20 or 10
    vh.emit("licence_set", {suspend = days, kind = "gun", why = c.what})
    local law = guns and vh.ticks() - gunsAt < 25000 and not guns.off and guns.classes ~= nil      -- then Gun permits says how long, and by letter
    text = text .. (law and ". A gun ban comes with it. Gun permits writes to you for how long" or ". Your gun permit is withdrawn for " .. days .. " days")
  end
  return text
end
function P.sentence(c, ask)                      -- what it would be now, with the sums as they are here
  local v = L.sentence(c, ask, {prison = running("prison"), traffic = isTraffic(c), fine = plain(c.fine), strict = tone == "strict"})
  if v.result == "fine" then v.sum = P.amount(v) end
  for _, r in ipairs(v.also or {}) do if r.result == "fine" then r.sum = P.amount(r) end end
  return v
end
function P.has(v, what) for _, r in ipairs({v, table.unpack(v.also or {})}) do if r.result == what then return true end end return false end
function P.fined(v) local sum = v.sum or 0 for _, r in ipairs(v.also or {}) do sum = sum + (r.sum or 0) end return sum end
-- What comes when you are guilty and say nothing: rows of two, for the paper and the judge's window. Known before, never a surprise.
function P.threat(c)
  local v, rows = P.sentence(c), {}
  if c.again then return rows end
  for _, r in ipairs({v, table.unpack(v.also or {})}) do
    if r.result == "prison" then rows[#rows + 1] = {"Prison", r.minutes .. " min"}
    elseif r.result == "fine" then rows[#rows + 1] = {r.share and "Fine, a share of your money" or "Fine", "$" .. r.sum}
    elseif r.result == "probation" then rows[#rows + 1] = {"Probation", r.days .. " days"}
    elseif r.result == "driving_ban" then rows[#rows + 1] = {"Driving ban", r.days .. " days"} end
  end
  if v.after then rows[#rows + 1] = {"Probation", v.after .. " days"} end
  if v.called then rows[#rows + 1] = {"In it", "the rest of the last sentence"} end
  return rows
end
local function verdict(c, h)                      -- the roll against the chance that was shown
  local chance = chanceOf(c)
  local roll = math.random(100)
  local guilty = roll <= chance
  local v = guilty and P.sentence(c, h.ask) or {result = "free", sum = 0, days = 0}
  h.over = v
  log("verdict%s: %s, chance %d %%, roll %d: %s, $%d, %d days%s", h.trial and " (trial run)" or "", c.what, chance, roll, v.result, P.fined(v), v.days, L.level(c) > 1 and ", a killing" or "")
  if c.again and not h.trial then                 -- an appeal: nothing is served twice
    local how = not guilty and "free" or math.random(100) <= 35 and "harder" or "upheld"
    my.case = nil
    S.undate("hearing")
    for _, x in ipairs(my.done) do if tostring(x.id) == c.id then x.result = how end end
    save()
    if how == "free" and my.rest and my.rest.id == c.id then      -- nothing is left of that sentence, its probation neither
      P.used(c.id)
      vh.emit("record_set", {probation = 0, from = ID})
      if mine() then book.set{probation = 0} end
      save()
    end
    if how == "free" then vh.emit("register_do", {act = "clear", id = c.id, why = "the appeal was won", from = ID}) elseif how == "harder" then vh.emit("register_do", {act = "harder", id = c.id, from = ID}) end
    h.over = {result = how, sum = 0, days = 0}
    local text = how == "free" and "The first verdict is lifted. Nothing of it stays in your register" or how == "harder" and "Guilty again, and harder: the entry stays a quarter longer" or "Guilty again. The verdict stands"
    letter("Your appeal is decided", "The matter: " .. c.what .. ". " .. text .. ".")
    return h.over, text
  end
  if not h.trial then decidedAt = vh.ticks() end
  if h.trial then return v, (guilty and "Guilty: " or "") .. RESULT[v.result] .. ". This was only a trial, nothing follows" end
  local text = carryOut(c, v)
  my.case = nil
  S.undate("hearing")
  table.insert(my.done, 1, {id = c.id, what = c.what, result = v.result, day = S.day(), seen = c.seen, damage = c.damage, photo = c.photo, open = v.open})
  while #my.done > 6 do table.remove(my.done) end
  save()
  for _, r in ipairs({v, table.unpack(v.also or {})}) do
    vh.emit("verdict", {from = ID, id = c.id, what = c.what, result = r.result, sum = r.sum or 0, days = r.days or 0, minutes = r.minutes, grade = c.grade, violent = c.violent or book.violent(c) or nil, gun = c.gun, worst = c.worst, after = r.after, killing = L.killing(c) or nil})
  end
  vh.emit("record_set", {id = c.id, state = "closed"})
  if mine() then
    book.set{id = c.id, state = "closed"}
    if guilty then
      local x = book.convict{id = c.id, what = c.what, grade = c.grade, violent = c.violent, gun = c.gun, worst = c.worst}
      if x then x.verdict, x.probation = true, P.has(v, "probation") or nil; book.save() end
    else reg.free(c.id, "not guilty") end
    my.decided = my.decided or {}
    if #my.decided < 20 then my.decided[#my.decided + 1] = {id = c.id, free = not guilty or nil} end
  end
  letter("The verdict", "The matter: " .. c.what .. ". " .. text .. ".")
  S.news(guilty and "The court: guilty of " .. c.what or "The court: not guilty of " .. c.what, {kind = "police", area = area()})
  S.deed("verdict", {points = guilty and -1 or 1, seen = "witness"})
  return v, text
end
local function inWriting(c, late)                 -- without you: by letter
  c.late, c.proper = true, nil
  local _, text = verdict(c, {})
  vh.note{kind = "alarm", title = "Court", text = (late and "You missed your hearing. " or "Decided in writing. ") .. text}
end

-- ---------------------------------------------------------------- the hearing: four rounds
local blood, bloodAt = 0, -1e9
vh.on("body", function(_, v) if type(v) == "table" then blood, bloodAt = tonumber(v.blood) or 0, vh.ticks() end end)
local custodyAt = -1e9                            -- Prison has you: a hearing waits until you are out
vh.on("custody", function(_, v) if type(v) == "table" and v.on == true then custodyAt = vh.ticks() end end)
local EMPTY = {[0x5595784F] = true, [vh.joaat("weapon_unarmed")] = true}
local ask
local function judge(c) return c.court == 2 and "Judge Acosta" or "Judge Whitmore" end
local function stopHearing(text)
  if not hearing then return end
  local h = hearing
  hearing = nil
  if h.panel then S.W.close(h.panel) end
  vh.dim(0, 300)
  if h.room and G.here() then vh.after(h.said and 6000 or 0, function() if not hearing then G.leave() end end) end      -- you hear the verdict standing
  vh.task_line("court")
  if text then say(text) end
end
local function finish(h)
  h.said = true
  if h.room then vh.task_line("court", {left = "Court", mid = "The judge thinks about it"}) else vh.dim(0.9, 500, "The judge thinks about it") end
  h.no, h.till, h.panel = 5, vh.ticks() + 20000, nil
  vh.after(2500, function()
    if hearing ~= h then return end
    local _, text = verdict(h.case, h)
    stopHearing()
    vh.note{kind = h.over.result == "free" and "info" or "alarm", title = "The verdict", text = text, seconds = 14}
  end)
end
local function answered(h, no, id)
  local c = h.case
  h.panel = nil
  if no == 1 and id == "guilty" then c.confessed = true
  elseif no == 2 and id == "notes" then c.against = nil
  elseif no == 3 and id == "sorry" then c.sorry = true
  elseif no == 4 and id ~= "nothing" then h.ask = id end
  log("hearing, question %d: %s", no, tostring(id))
  if no == 4 then return finish(h) end
  h.no, h.till = no + 1, vh.ticks() + 45000
  vh.after(700, function() if hearing == h then ask(h) end end)
end
function ask(h)
  local c, no = h.case, h.no
  local chance, parts = chanceOf(c)
  local text, options
  if no == 1 then
    text = "You are here because of this: " .. c.what .. (c.often and ". It is the third offence in twelve days, so I treat it like a crime" or c.again and ". You want it heard again" or "") .. ". Is it true?"
    options = {{id = "guilty", text = "Yes, it was me", right = "a milder verdict"}, {id = "not", text = "No"}}
  elseif no == 2 then
    local words = {}
    for i, p in ipairs(parts) do words[i] = p[1] .. " " .. (p[2] > 0 and "+" or "") .. p[2] end
    text = "The evidence. " .. table.concat(words, ", ") .. ". Chance of a conviction: " .. chance .. " %"
    options = {{id = "notes", text = "Show your photo or diary", why = not c.against and "There is no photo against you" or not (c.photo or running("planner")) and "You have neither" or nil}, {id = "go", text = "Go on"}}
  elseif no == 3 then
    text = "Do you want to say something to it?"
    options = {{id = "sorry", text = "I am sorry", right = "a smaller fine"}, {id = "was", text = "It was not like that"}, {id = "nothing", text = "Say nothing"}}
  else
    text = "The last word is yours. What do you ask for, if I find you guilty?"
    options = {{id = "less", text = "A fine I can pay", why = (c.grade == 3 or c.often) and "Not in a severe matter" or c.grade == 2 and not isTraffic(c) and "It is a fine anyway, in three parts" or nil}, {id = "work", text = c.grade == 1 and "A course instead of the fine" or "Work instead of a fine", why = (c.grade == 3 or c.often) and "Not in a severe matter" or c.grade == 1 and not isTraffic(c) and "Only for traffic matters" or nil},
               {id = "chance", text = "A second chance: probation", why = (c.grade ~= 2 or c.often) and "Only in a middle matter" or c.rest and "You had one, and it was not over" or nil}, {id = "nothing", text = "I leave it to the court"}}
  end
  h.till = vh.ticks() + 45000
  if not h.room then vh.dim(0.35, 400) end
  -- The window: what the judge says, on the second question the evidence line by line, and the chance the verdict is rolled against.
  local facts, says = {}, text
  if no == 2 then
    says = "Here is the evidence. What do you say to it?"
    for i, p in ipairs(parts) do facts[i] = {p[1], (p[2] > 0 and "+" or "") .. p[2] .. " %", tone = p[2] > 0 and "bad" or "good"} end
  else
    facts[1] = {"Matter", c.what}
    local words = {}
    for _, x in ipairs(no == 1 and P.threat(c) or {}) do facts[#facts + 1] = {x[1], x[2], tone = "warn"} words[#words + 1] = x[1] == "In it" and x[2] or x[1] .. " " .. x[2] end
    -- the small panel comes when the window cannot, and shows no facts: so the judge says it (2026-12-27)
    if #words > 0 then text = text .. " If the court finds you guilty: " .. table.concat(words, "  ·  ") .. "." end
  end
  facts[#facts + 1] = {kind = "bar", text = "Conviction", right = chance .. " %", value = chance / 100, tone = chance >= 50 and "bad" or "warn"}
  h.panel = S.W.talk{window = {title = h.trial and "A hearing, only to try it" or "The hearing", sub = judge(c), right = no .. " of 4", icon = "note", facts = facts, says = says}, name = judge(c), side = "Question " .. no .. " of 4", text = text, options = options, seconds = 40, on_answer = function(id) if hearing == h and h.no == no then answered(h, no, id) end end}
  if not h.panel then answered(h, no, nil) end    -- no panel can come now: the court goes on without your answer
end
local function begin(c, trial)
  if hearing then return end
  local ped = S.me()
  c.late = not trial and minutesLeft(c) < -15 or c.late or nil
  c.proper = not c.late and EMPTY[vh.weapon(ped) or 0x5595784F] and not (vh.ticks() - bloodAt < 8000 and blood >= 20) or nil
  local p = S.pos(ped)
  hearing = {case = c, confessed = c.confessed, no = 1, till = vh.ticks() + 45000, at = {x = p.x, y = p.y, z = p.z}, trial = trial}
  local h = hearing
  log("hearing begins%s: late %s, proper %s", trial and " (trial run)" or "", tostring(c.late), tostring(c.proper))
  -- In the court room, with a clerk, the other side, and your lawyer when you have one. Is there none, at the door, in the dark, as before.
  h.coming = true
  G.go("court", {spot = "stand", people = {"clerk", "other", c.lawyer and c.lawyer > 0 and "lawyer" or nil}, text = trial and "A hearing, only to try it" or courtOf(c).name}, function(ok, why)
    if hearing ~= h then if ok then G.leave() end return end
    h.coming, h.room, h.till = nil, ok or nil, vh.ticks() + 45000
    log("the hearing is %s", ok and "in the court room" or "at the door: " .. tostring(why))
    if ok then local q = S.pos(S.me()); h.at = {x = q.x, y = q.y, z = q.z} else vh.dim(1, 600, trial and "A hearing, only to try it" or courtOf(c).name) end
    vh.after(1800, function() if hearing == h then ask(h) end end)
  end)
end
local putOff
G.left = function(why) if hearing and why ~= "load" then hearing.room = nil; putOff(why == "stars" and "the police are after you" or why == "mission" and "something else is more important" or why == "dead" and "you are hurt" or "you left the court room") end end
function putOff(why)                              -- something came between: tomorrow, at the same hour
  local h = hearing
  stopHearing("the hearing is put off: " .. why)
  if h and not h.trial then
    local c = h.case
    c.day, c.warned, c.confessed, c.sorry = S.day() + 1, nil, h.confessed, nil      -- what you had told the detective before stays said
    S.date("hearing", "Hearing: " .. c.what, c.day, c.hour, courtOf(c))
    save()
  end
end
function forward(less)                            -- the next full hour the court is open. less: what the lawyer made of the price
  local c = my.case
  if not c then return say("you have no hearing") end
  local price = less or forwardPrice()
  local paid, no = pay(price, "an early hearing")
  if not paid then return unpaid(price, no) end
  local hour = S.hour() + 1
  c.day, c.hour, c.warned = S.day(), hour, nil
  if hour > 16 then c.day, c.hour = c.day + 1, 9 elseif hour < 9 then c.hour = 9 end
  save()
  S.date("hearing", "Hearing: " .. c.what, c.day, c.hour, courtOf(c))
  say("the hearing is " .. whenText(c) .. " now")
  return true
end

-- ---------------------------------------------------------------- the prompts at the places
local spotAt = {}                                 -- what -> the place it stands at
local function spot(what, q, radius, text, fn, price)
  if spots[what] and spotAt[what] ~= q then vh.note_close(spots[what]) spots[what] = nil end      -- into the hall or out of it: the other place
  if spots[what] then return end
  spotAt[what] = q
  spots[what] = vh.prompt{text = text, price = price, at = {x = q.x, y = q.y, z = q.z}, radius = radius, on_use = fn}
end
local function unspot(what) if spots[what] then vh.note_close(spots[what]); spots[what] = nil end end
local function odds(c) return math.max(5, math.min(90, 65 + (c.damage and 15 or 0) - 10 * others(c))) end      -- of a letter to the witness: 20 more than your own words
local function prepare(q)                         -- in person: one thing, and only one
  local c = my.case
  if not c or c.lawyer < 1 or c.plan then return end
  local damage, soon = math.floor(damageSum(c) * 2 / 3 + 0.5), math.floor(forwardPrice() / 2 + 0.5)
  local function money(sum) return not canPay(sum) and "Not enough money" or nil end
  vh.talk{ped = q and S.alive(q.ped) and q.ped or nil, name = "Lawyer", text = "There is time to prepare one thing before the hearing. What shall it be?", seconds = 60, options = {
    {id = "photo", text = "Take their photo apart", right = "20 % less", why = not c.against and "There is no photo against you" or nil},
    {id = "witness", text = "Write to the witness", right = odds(c) .. " in 100", why = c.seen ~= "witness" and "There is no witness" or c.witness and "The witness was asked already" or nil},
    {id = "damage", text = "Settle the damage for a third less", right = "$" .. damage, why = c.damage and "It is paid" or money(damage)},
    {id = "soon", text = "Get an early date", right = "$" .. soon, why = money(soon)},
    {id = "no", text = "I think about it"}}, on_answer = function(id)
      if my.case ~= c or c.plan or hearing then return end
      if id == "photo" and c.against then
        c.against = nil
        say("your lawyer takes the photo apart. It counts no more")
      elseif id == "witness" and c.seen == "witness" and not c.witness then
        c.witness = math.random(100) <= odds(c) and "persuaded" or "refused"
        say(c.witness == "persuaded" and "the witness is not so sure any more" or "the witness stays with it")
      elseif id == "damage" and not c.damage then if not makeGood(damage) then return end
      elseif id == "soon" then if not forward(soon) then return end
      else return end
      c.plan = id
      save()
      log("prepared with the lawyer: %s, chance now %d %%", id, (chanceOf(c)))
    end}
end
local function lawyerTalk(q)
  local c = my.case
  if not c then return end
  local good, top = S.cost(L.PRICE[1]), S.cost(L.PRICE[2])
  local chance = chanceOf(c)
  vh.talk{ped = q and S.alive(q.ped) and q.ped or nil, name = "Lawyer", text = "Your matter: " .. c.what .. ". Chance of a conviction now: " .. chance .. " %. What can I do for you?", seconds = 60, options = {
    {id = "1", text = "A good lawyer, 15 % less", right = "$" .. good, why = c.lawyer >= 1 and "You have one" or not canHire(good) and "Not enough money" or nil},
    {id = "2", text = "A top lawyer, 30 % less", right = "$" .. top, why = c.lawyer >= 2 and "You have one" or not canHire(top) and "Not enough money" or nil},
    {id = "plan", text = "Let us prepare the hearing", why = c.lawyer < 1 and "Hire one of us first" or c.plan and "That is done" or nil},
    {id = "no", text = "I think about it"}}, on_answer = function(id)
      if id == "1" or id == "2" then hire(tonumber(id)) elseif id == "plan" then vh.after(250, function() if my.case == c and not hearing and S.free() then prepare(q) end end) end
    end}
end
local function warrant() if mine() then return book.book.warrant == true end return theirs ~= nil and theirs.warrant == true end
local function bail()
  local price = S.cost(1000)
  vh.talk{name = "Bail bondsman", text = "There is a warrant for you. I can take care of that.", seconds = 40, options = {{id = "yes", text = "Pay the bail", right = "$" .. price, why = not canPay(price) and "Not enough money" or nil}, {id = "no", text = "No, thanks"}},
    on_answer = function(id)
      if id ~= "yes" or not warrant() then return end
      local paid, no = pay(price, "the bail bondsman")
      if not paid then return unpaid(price, no) end
      vh.emit("record_set", {warrant = false, bail = true})
      if mine() then book.set{warrant = false} end
      say("the warrant is gone")
    end}
end
local function due()                              -- an appointment of the register, a jury or a small claim, here at the door: text, fn
  local d = type(list_.dates) == "table" and list_.dates[1]
  if type(d) == "table" and type(d.text) == "string" and not reg.shut() then return d.text, function() vh.emit("register_do", {act = d.act, id = d.id, from = ID}) end end
  return civic.waiting()
end
local LAWYERS = {"s_f_x_aa_officeworkermid_00", "s_m_x_aa_officeworkermid_00", "s_m_x_aa_officeworkercasual_00"}
local office                                      -- the law firm you are at: its place
local function atOffice(q)                        -- nil: you are at none, or have no matter
  if office and office ~= q then D.drop(office.id) office = nil end
  if not q then return end
  office = q
  D.host(q.id, {model = LAWYERS, pose = "clipboard", name = "Lawyer", text = "Talk to a lawyer", radius = 3, on_use = lawyerTalk}, {inside = cfg.person, outside = cfg.person, radius = 14})
end
local function tickSpots()
  local ped = S.me()
  local c = my.case
  local free = ped and S.free() and not hearing and not S.car(ped)
  local q, d = nearest("law")
  atOffice(free and c and q and d < 40 and q or nil)
  q, d = nearest("bail")
  if free and q and d < 40 and warrant() then spot("bail", q, 14, "Talk to the bail bondsman", bail) else unspot("bail") end
  local left = c and minutesLeft(c)
  local text, fn = nil, nil
  if free and not (c and left <= 75) then text, fn = due() end
  q, d = nearest("court")
  local at, radius = nil, nil
  if q then at, radius = counterOf(q) end
  if text and q and d < 60 and #text <= 60 then spot("door", at, radius, text, function() unspot("door"); if S.free() then fn() end end) else unspot("door") end
  if free and c and left <= 60 and left > -120 and S.far(S.pos(ped), courtOf(c)) < 60 then
    at, radius = counterOf(courtOf(c))
    spot("court", at, radius, "Go in to your hearing", function() if my.case == c and not hearing and S.free() then unspot("court"); begin(c) end end)
  else unspot("court") end
end

-- ---------------------------------------------------------------- once a second
local seenDay
function leaves()                                 -- called by turn(), whoever noticed it first: the beat or an event
  if hearing then putOff("somebody else is there now") end
end
function comes()                                  -- the other one: their own matters, and nobody waits for the first one
  book.turn()
  if witness then S.leave(witness, "done"); witness = nil end
  for what in pairs(spots) do unspot(what) end
  atOffice(nil)
  theirs, seenDay, list_ = nil, nil, {}
  civic.forget()
  reg.choose(nil)
  S.undate("hearing")
  local c = my.case
  if c then sentAt = vh.ticks(); S.date("hearing", "Hearing: " .. c.what, c.day, c.hour, courtOf(c)) end
  log("the matters of %s", whose)
end
local function tick()
  local now, ped = vh.ticks(), S.me()
  local level = ped and n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) or 0
  if level > 0 then starsAt = now end
  if not ped or vh.paused() then if hearing then hearing.till = now + 45000 end return end
  if hearing then
    local h = hearing
    if n("ENTITY::IS_ENTITY_DEAD", ped) then return putOff("you are hurt") end
    if inMission() then return putOff("something else is more important") end
    if turn() then return end
    if n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) > 0 and not h.trial then return putOff("the police are after you") end
    if now - (h.saidAt or -9999) >= 3000 then h.saidAt = now; vh.emit("event_running", {id = ID}) end      -- the street begins nothing beside a hearing
    if h.coming then return end                   -- on the way into the room
    if S.far(S.pos(ped), h.at) > 30 then return putOff("you walked away") end
    if now > h.till then answered(h, math.min(4, h.no), nil) end
    return
  end
  if inMission() then return tickSpots() end
  pursuit(now, level)
  book.turn()
  turn()
  local today = S.day()
  if seenDay ~= today then
    if seenDay and today < seenDay then           -- an older save was loaded
      for _, m in ipairs(my.matters) do if m.day > today then m.day = today end end
      if my.last and my.last > today then my.last = today end
      if my.rest and (tonumber(my.rest.from) or today) > today then my.rest = nil end
    end
    seenDay, my.on = today, today
    book.tick(false)
    for i = #my.matters, 1, -1 do local m = my.matters[i]; if today - m.day >= (m.grade == 1 and 7 or 20) then table.remove(my.matters, i) end end
    for i = #my.debts, 1, -1 do
      local d = my.debts[i]
      if d.day - today > 5 then d.day = today + 1 end
      if d.day <= today then
        table.remove(my.debts, i)
        local missing = fine(d.sum, d.what .. ", a part of the fine")
        if missing > 0 then my.debts[#my.debts + 1] = {sum = missing, day = today + 1, what = d.what} end
      end
    end
    if my.case and my.case.day - today > 3 then my.case.day = today + 1 end
    save()
  end
  if mine() and reg.tick() then reg.say() end
  owedTick(now)
  civic.tick()
  if not my.case then choose() end
  local c = my.case
  if c then
    local left = minutesLeft(c)
    if now - custodyAt < 10000 and left < 60 then
      c.day, c.warned = S.day() + 1, nil
      save()
      S.date("hearing", "Hearing: " .. c.what, c.day, c.hour, courtOf(c))
      log("in custody: the hearing waits a day")
    elseif left <= -120 then inWriting(c, true)
    elseif left <= 75 and not c.warned then
      c.warned = true
      save()
      vh.note{kind = "alarm", title = "Court", text = "Your hearing is in about " .. about(realMinutes(c)) .. ": " .. courtOf(c).name}
    end
  end
  tickSpots()
  tickWitness()
end
vh.every(1000, tick)
local startedAt = vh.ticks()
vh.every(5000, function()
  vh.emit("court_state", {from = ID, summons = cfg.summons == true, due = spots.court ~= nil or hearing ~= nil})      -- due: the key at the door is ours, not that of a visitor
  if not mine() then return end
  book.say()
  reg.say()
  vh.emit("tone", {value = reg.tone(), from = ID, chosen = vh.store.get("tone_chosen", false) == true})
  if not S.me() or vh.paused() or inMission() or hearing or vh.ticks() - startedAt < 20000 then return end
  if cfg.summons then adopt(ownOpen()) else noSummons() end
end)

-- ---------------------------------------------------------------- the phone
local function reasons(c)
  local chance, parts = chanceOf(c)
  local items = {}
  for i, p in ipairs(parts) do items[i] = {text = p[1], right = (p[2] > 0 and "+" or "") .. p[2] .. " %", tone = p[2] > 0 and "warn" or "good"} end
  return chance, items
end
local LAWYER = {[0] = "Duty lawyer", [1] = "A good lawyer", [2] = "A top lawyer"}
local function acts(c)                            -- what can be done before the hearing, for the paper and for the law firm in Contacts
  local good, top, damage, soon = S.cost(L.PRICE[1]), S.cost(L.PRICE[2]), damageSum(c), forwardPrice()
  local function money(sum) return not canPay(sum) and "Not enough money" or nil end
  return {
    {kind = "button", act = "good", text = "Hire a good lawyer", right = "$" .. good, why = c.lawyer >= 1 and "You have one" or not canHire(good) and money(good) or nil},
    {kind = "button", act = "top", text = "Hire a top lawyer", right = "$" .. top, why = c.lawyer >= 2 and "You have one" or not canHire(top) and money(top) or nil},
    {kind = "button", act = "damage", text = "Pay the damage", right = "$" .. damage, why = c.damage and "Paid" or money(damage)},
    {kind = "button", act = "speak", text = "Ask somebody to speak for you", why = c.speaks and "Somebody does" or nil},
    {kind = "button", act = "notes", text = "Send your photo or diary", why = not c.against and "There is no photo against you" or not (c.photo or running("planner")) and "You have neither" or nil},
    {kind = "button", act = "soon", text = "Bring the hearing forward", right = "$" .. soon, why = money(soon)},
    {kind = "button", act = "letter", text = "Let it be decided in writing", confirm = "Without you the chance of a conviction is 10 % higher. Decide it now?"},
    {kind = "button", act = "way", text = "The way to the court"},
  }
end
local function act(what)
  local c = my.case
  if what == "appeal" then return appeal() end
  if not c then return say("you have no hearing") end
  if what == "good" then hire(1) elseif what == "top" then hire(2) elseif what == "damage" then makeGood() elseif what == "notes" then notes() elseif what == "soon" then forward()
  elseif what == "speak" then speak() elseif what == "way" then guide(courtOf(c)) elseif what == "letter" and not hearing then inWriting(c) end
end
vh.on("docs_ask", function()
  local c, list = my.case, {}
  local items, sub, tone = {}, nil, "quiet"
  if c then
    local chance, why = reasons(c)
    sub, tone = "Hearing " .. whenText(c), "warn"
    items[1] = {kind = "card", text = c.what:gsub("^%l", string.upper), sub = courtOf(c).name, right = chance .. " %", tone = "warn",
      fields = {{"When", whenText(c)}, {"Real minutes from now", tostring(realMinutes(c))}, {"Your lawyer", LAWYER[c.lawyer]}, {"It happened in", c.area}}}
    items[2] = {kind = "section", text = "Chance of a conviction: " .. chance .. " %"}
    for _, it in ipairs(why) do items[#items + 1] = it end
    local rows = P.threat(c)
    if #rows > 0 then items[#items + 1] = {kind = "section", text = "If you are guilty"} end
    for _, x in ipairs(rows) do items[#items + 1] = {text = x[1], right = x[2], tone = "warn"} end
    items[#items + 1] = {kind = "section", text = "Before the hearing"}
    for _, a in ipairs(acts(c)) do items[#items + 1] = a end
    if c.lawyer > 0 and not c.plan then items[#items + 1] = {kind = "text", text = "Your lawyer can prepare one thing with you before the hearing. Go to a law firm in person."} end
    if c.seen == "witness" and not c.witness then items[#items + 1] = {kind = "text", text = "The witness is often near the place where it happened. Talk to them in person."} end
  else
    local m = appealable()
    items[1] = {kind = "text", text = "You have no hearing. A fine of the last seven days can be appealed: without a conviction the money comes back."}
    if m then items[2] = {kind = "button", act = "appeal", text = "Appeal: " .. m.what, right = "$" .. m.fine, sub = "Chance of a conviction: " .. chanceOf{id = m.id, seen = m.seen, against = m.against, lawyer = 0} .. " %"} end
  end
  local left = P.now()
  if left then items[#items + 1] = {kind = "text", text = "You are on probation for " .. left.what .. ". Convicted again before it is over, you serve " .. (running("prison") and left.minutes .. " minutes more" or "the rest as a second fine") .. ". A small matter does not count."} end
  civic.items(items)
  for i, d in ipairs(my.done) do
    if i == 1 then items[#items + 1] = {kind = "section", text = "Verdicts"} end
    items[#items + 1] = {text = d.what:gsub("^%l", string.upper), right = RESULT[d.result] or "", tone = d.result == "free" and "good" or "quiet"}
  end
  list[1] = {id = "matter", group = "Police", name = "Court", sub = sub or civic.sub() or "No hearing", tone = tone, items = items}
  if mine() then list[2] = reg.paper() end
  vh.emit("docs", {from = ID, list = list})
end)
vh.on("doc_do", function(_, v)
  if type(v) ~= "table" or v.from ~= ID or civic.press(v.act) then return end
  if mine() and reg.press(v.act) then return reg.say() end
  act(v.act)
end)
vh.on("contacts_ask", function()
  local c, list = my.case, {}
  if c then
    local a = acts(c)
    list[1] = {id = "firm", name = "Lucretia Law Group", sub = "Your lawyers, for the hearing " .. whenText(c), acts = {a[1], a[2], a[5]}}
  end
  vh.emit("contacts", {from = ID, list = list})
end)
vh.on("contact_call", function(_, v) if type(v) == "table" and v.from == ID then act(v.act) end end)
vh.on("date_ask", function() local c = my.case; if c then S.date("hearing", "Hearing: " .. c.what, c.day, c.hour, courtOf(c)) end end)
vh.on("day_ask", function() if my.case then vh.emit("day_line", {from = "Court", text = "hearing " .. whenText(my.case)}) end end)
vh.on("save_loaded", function()                   -- the store belongs to this save again
  book.reload()
  if whose then local raw = vh.store.get("court_" .. whose, nil); if type(raw) == "table" then open(raw) end end
  civic.forget()
end)
vh.on("player_spawned", function()                -- a load, a death, the other one: the judge's question and the line at the top go with the hearing
  D.stop(); office = nil; civic.forget()
  if hearing then local h = hearing; hearing = nil; if h.panel then S.W.close(h.panel) end; if h.room and G.here() then G.drop() end; vh.task_line("court"); vh.dim(0, 0) end
  witness, spots, bringing = nil, {}, false
end)
vh.on_stop(function()
  stopHearing()
  for what in pairs(spots) do unspot(what) end
  D.stop()
  if mine() then reg.stop() end
end)
vh.emit("record_ask", {})

-- ---------------------------------------------------------------- page
local page = vh.page("Record and court")
page:section("Your matter")
page:status("Charge", function() return my.case and my.case.what or "none" end)
page:status("Hearing", function() return my.case and whenText(my.case) .. ", in about " .. about(realMinutes(my.case)) or "none" end)
page:status("Court", function() return my.case and courtOf(my.case).name or "-" end)
page:status("Your lawyer", function() return my.case and LAWYER[my.case.lawyer] or "-" end)
page:status("Chance of a conviction", function() return my.case and chanceOf(my.case) .. " %" or "-" end)
page:help("What it is made of stands in Documents on your phone, with the prices of the lawyers.")
page:status("If you are guilty", function()
  local words = {}
  for _, x in ipairs(my.case and P.threat(my.case) or {}) do words[#words + 1] = x[1] .. " " .. x[2] end
  return #words > 0 and table.concat(words, ", ") or "-"
end)
page:status("Rest of a sentence", function() local r = P.now() return r and (running("prison") and r.minutes .. " min" or "a second fine") .. ", if you are convicted again within " .. r.till - S.day() .. " days" or "none" end)
page:action("The way to the court", function() act("way") end)
page:action("The way to a lawyer", function() guide((nearest("law"))) end)
page:action("The way to the witness", function()
  local c = my.case
  if not c or c.seen ~= "witness" or not c.at then return say("there is no witness to talk to") end
  if c.witness then return say("you talked to the witness already") end
  guide(c.at, "the witness")
end)
page:action("Hire a good lawyer", function() hire(1) end)
page:help("$2,500: 15 % less. The duty lawyer costs nothing and changes nothing.")
page:action("Hire a top lawyer", function() hire(2) end)
page:help("$9,000: 30 % less.")
page:action("Pay the damage", function() makeGood() end)
page:action("Ask somebody to speak for you", speak)
page:help("In testing. Somebody who knows you well: 10 % less. Friends, neighbours and people you work for count.")
page:action("Send your photo or diary", notes)
page:help("When a photo shows you. Use Photo mode where it happened, or have the diary of Planner.")
page:action("Bring the hearing forward", function() forward() end)
page:help("$500: the next full hour the court is open.")
page:action("Let it be decided in writing", function() act("letter") end)
page:help("You need not come. The chance of a conviction is 10 % higher, and the verdict is there at once.")
page:action("Appeal against the last fine", appeal)
page:section("So far")
page:status("Last verdict", function() local d = my.done[1]; return d and d.what .. ": " .. RESULT[d.result] or "none" end)
page:status("The last verdicts", function()       -- kept since 1.0 and shown in no row: the six the court remembers
  local free = 0
  for _, d in ipairs(my.done) do if d.result == "free" then free = free + 1 end end
  return #my.done == 0 and "none" or #my.done - free .. " guilty, " .. free .. " not guilty"
end)
page:status("Who keeps the record", function() return mine() and "this part: " .. #book.list .. " entries" or "Police Supremacy" end)
page:status("Waiting for the court", function() return tostring(#my.matters) end)
local lastRow = page:status("Still to pay", function() local sum = 0; for _, d in ipairs(my.debts) do sum = sum + d.sum end return "$" .. sum end)
local LIST = {
  {id = "summons", label = "Summons to court", section = "How it works", default = true, help = "Middle and severe matters, and the third small one within five days of the game, come before a judge. Off: only your own appeals."},
  {id = "cap", label = "Highest fine", options = {"$50,000", "$250,000", "$1,000,000", "No limit"}, default = 2, help = "In testing. A crime costs 5 % of your money, a killing 15 %, several dead or an officer 25 %. Strict: half as much again. It never comes to more than this."},
  {id = "person", label = "Lawyers in person", default = true, help = "In testing. At a law firm your lawyer waits inside when its doors are open and there is a safe place to stand, else in front of it. Off: a key at the entrance opens the same talk."},
  {id = "jury", label = "Jury duty", section = "Without a crime", default = true, help = "In testing. Now and then a letter calls you as a juror, when nothing is open and you have no conviction. You can always excuse yourself."},
  {id = "claims", label = "Small claims", default = true, help = "In testing. Wages that were kept back, a damage you did: remind, settle, or go to the small claims court. Nothing of it comes into the register."},
  {id = "tone", label = "How strict life is", section = "Register", options = {"Relaxed", "Serious", "Strict"}, default = 1, help = "In testing. The same choice as in Police Supremacy. Relaxed: entries go twice as fast, offices by phone. Serious: normal times, appointments at the courthouse. Strict: everything takes twice as long."},
  {id = "stays", label = "How long entries stay", options = {"As the line above says", "Short", "Normal", "Long", "For ever"}, default = 1, help = "Counts here while Police Supremacy is off. Normal: a small matter 7 days, an offence 12, a crime 30 days after the sentence."},
}
cfg = page:settings(LIST, function(id)
  if id == "tone" then vh.store.set("tone_chosen", true); tone = reg.tone() end
  if mine() and (id == "tone" or id == "stays") then vh.emit("tone", {value = reg.tone(), from = ID, chosen = true}); reg.say() end
end)
tone = reg.tone()
local toneRow                                     -- the settings follow each other, each heading is a row of its own
for _, e in ipairs(LIST) do if lastRow then lastRow = lastRow + (e.section and 2 or 1); if e.id == "tone" then toneRow = lastRow end end end
function setTone(v, quiet)
  cfg.tone, tone = v, ({"relaxed", "serious", "strict"})[v]
  vh.store.set("cfg.tone", v)
  vh.store.set("tone_chosen", true)
  if toneRow then page:set(toneRow, v) end
  if not quiet then vh.emit("tone", {value = tone, from = ID, chosen = true}) end
end
if page.link and vh.has("every") then
  local regPage = vh.page("Register")
  local was
  vh.every(5000, function()
    if mine() then was = true return reg.page(regPage) end
    if was ~= false then was = false; regPage:clear(); regPage:info("Police Supremacy keeps the register. Its page has the same entries, and Documents on your phone as well.") end
  end)
  page:section("Register")
  page:link("Register: what stands there, and what you can do", regPage)
  page:help("In testing. Filled here while Police Supremacy is off.")
end
vh.after(16000, function() if mine() then reg.lines(true); reg.askVouch() end end)
page:section("Try it")
page:action("Try it: jury duty", function()
  if not S.free() then return say("not now") end
  civic.call()
  my.jury.day = S.day()
  civic.jury()
end)
page:help("In testing. A case of today. Between 9 and 17, and at the courthouse unless life is relaxed.")
page:action("Try it: a hearing now", function()
  if hearing then return say("a hearing is going on") end
  if not S.free() then return say("not now") end
  local c = my.case
  local t = {id = "trial", what = "speeding by far", grade = 2, seen = "officer", fine = 400, area = area(), day = S.day(), hour = S.hour(), court = 1, lawyer = 0, from = "traffic-law"}
  if c then for k, v in pairs(c) do t[k] = v end end
  begin(t, true)
end)
page:help("Four questions, no consequences, in the court room if Shops and counters has it, else where you stand. With a hearing ahead it takes your own matter as it is now.")
page:action("Try it: a summons", function()
  if my.case then return say("one matter at a time") end
  if inMission() then return say("not now") end
  summon({id = "try:" .. vh.ticks(), what = "a trial matter", grade = 1, seen = "nobody", fine = 0, area = area(), day = S.day(), from = ID})
end)
page:help("A real summons for a small made-up matter: a suspicion only, so the chance of a conviction is low.")
