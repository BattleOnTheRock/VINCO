-- Economy & money balancer: money gets a use. Living costs, income tax, insurance, bills, late fees, a loan and a credit score,
-- by the game's own days. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS > Library. In testing.
--   your money      vh.cash (wallet) and vh.bank (account), both read with the game's own getters. Income is what makes the two
--                   together grow, so taking money out of a machine is no income.
--   collecting      vh.cash_take, from the wallet only: the bank account is never touched, the mod has no safe way to do that
--   by the week     rent, electricity and water by your lifestyle, each on its own day. If you own a home (Home and sleep), there is
--                   property tax instead of rent
--   the car         a car you register is known by its model: road tax and, if you want it, insurance, by the week. A driving
--                   licence needs a short test. Driving without: fines when the police stop you (Police Supremacy, or a star)
--   sales tax       prices are shown without it, as in America: what you spend is seen as the two together getting smaller, and
--                   the tax is taken from the wallet right after, on its own
--   fees            a machine: the account goes down and the wallet up by the same amount; the account itself costs a weekly fee
--   investments     money you hand over from the wallet, kept by this mod, without any limit
--   investigations  large or many deposits (into the game's account or here) make the bank suspicious, as the $10,000 rule in the
--                   US does; then the investments and loans are frozen for some days. The money in the game's account is
--                   taken out by the game's own transaction (vh.bank_take), kept in this mod's store and paid back at the end
--   the loan        vh.cash_add, the game's own pay-in
--   on the phone    Bank, Invest (deposits, fixed deposits, shares), Taxes and Licences (vh.phone_app). A bill can be paid out of the
--                   game's account there: vh.bank_take, and it counts once the account shows it
--   licences        car, boat, aircraft: a test; a gun permit: a fee and a day. Police Supremacy asks for them (event "economy")
--   documents       every contract, policy, assessment and registration as a paper in Phone apps (events "docs_ask", "docs", "doc_do")
--   other mods      send a bill with vh.emit("bill", {from = "...", what = "...", amount = 120, kind = "medical"}); this one answers
--                   every few seconds with the event "economy" {owe = dollars, late, points = on your licence, papers}
--   forged papers   "forged" {what = "car" or "gun"} (Backroom) puts a licence there that is none, "forged_found" {what} takes it
--                   away again (Police Supremacy found out), "points_gone" {points} takes points off the licence
--   more.lua        the second file: the balance (what a day costs, what work pays), where money came from, how a frozen account is
--                   freed, the tax return, the debt collector, a claim to the insurance, the driving test's rules, news and shares.
--                   Without it (or without stage.lua beside it) everything is as it was before 0.5
--   permit.lua      the gun permit and its rules, the same file as in Licence and wallet: while that part keeps the permit, it is only
--                   shown here, and what it tells is written down so that this one can go on when it is switched off
--   invest.lua      the app Invest; card.lua: the card beside the phone. Both only to keep main.lua under 200 locals
--   ledger.lua      the sixth: the account book of the menu (vh.ledger) with four pots and receipts, the comparison after a load, and
--                   the laundrette for money nobody can explain
--   taxes.lua       the fourth: income tax once a day, off each wage, or put aside by yourself; bands; an audit in three questions
--   credit.lua      the fifth: why the score is what it is, loans for a car or a business, instalments, what is taken for a debt that is
--                   never paid, a plan with a trustee, four more insurances, what our counters are for ("office_case")
--   glance.lua      the third file: the money at a glance (what came from where, what it went for, an hour of work, goals in hours of
--                   work), a budget, a bonus for several trades in a day, a letter each week. Events "money_goal_ask" / "money_goal"
-- A character's bills, loan and score are kept in vh.store, each has their own. The save of the game knows nothing of them.

local function n(name, ...) return vh.native(name, ...) end
local receipts                                    -- receipts.lua: an older save gives the money back, so what it paid for is asked about
local M, makeMore, stage                          -- more.lua, once it is running; what makes it; what the mods share
if vh.read_file then
  local text, common = vh.read_file("more.lua"), vh.read_file("stage.lua")
  if text and common and vh.read_file("taxes.lua") and vh.read_file("credit.lua") then makeMore, stage = load(text, "=more")(), load(common, "=stage")(); receipts = load(vh.read_file("receipts.lua"), "=receipts")() end
end
local P = vh.read_file and vh.read_file("permit.lua")      -- the rules of the gun permit; without the file it is a fee and a day, as before
P = P and load(P, "=permit")()()
local files = {}                                  -- invest.lua, card.lua: what they give back (here, because further down "load" is our own)
for _, f in ipairs({"invest", "card"}) do local text = vh.read_file and vh.read_file(f .. ".lua"); files[f] = text and load(text, "=" .. f)() end
-- food and phone a day; rent, electricity and water a week
local LIFE = {
  {"Nothing", 0, 0, 0, 0}, {"Drifter", 20, 0, 0, 0}, {"Modest", 25, 180, 35, 15},
  {"Comfortable", 60, 650, 90, 35}, {"Luxury", 200, 2400, 300, 120},
}
local PROPERTY_TAX, ROAD_TAX, CAR_INSURANCE = 0.01, 12, 40   -- a week: share of a home's price, dollars for each registered car
local REGISTER, LICENCE_FEE, TEST_TIME, TEST_WAY = 85, 48, 120, 800   -- dollars; seconds and metres of the driving test
local POINTS_OUT, SUSPENDED_DAYS = 12, 7          -- Florida takes the licence at twelve points
local LOANS = {500, 1000, 2500, 5000}
local PREMIUM, COVER = 30, 0.8                    -- health insurance: dollars a day, the share it pays
local LOAN_DAYS, MOST_OWED, LOAD_NEAR = 10, 2000000000, 30000      -- after how many days a bill is late and what that costs: settings (lateAfter, lateFee). MOST_OWED: a late bill stops growing there; LOAD_NEAR: ms after a black screen in which the end of this run may be a load
local MACHINE_FEE, ACCOUNT_FEE, FREE_FROM = 3, 12, 1500   -- dollars; a week's account fee is waived from this much money in the bank
local REPORT, FROZEN_DAYS = 10000, 3              -- a deposit of this size is reported; days an investigation takes
local FUNDS = {                                   -- what a day does: on average, and how far it swings
  {id = "savings", name = "Savings", mean = 0.002, swing = 0, info = "0.2 % a day, safe"},
  {id = "fund", name = "Index fund", mean = 0.004, swing = 0.015, info = "0.4 % a day on average, small ups and downs"},
  {id = "shares", name = "Shares", mean = 0.007, swing = 0.06, info = "0.7 % a day on average, can lose a lot"},
}
local TERMS = {{days = 3, rate = 0.004}, {days = 7, rate = 0.006}, {days = 14, rate = 0.009}}   -- fixed deposits: interest a day
local STOCKS = {                                  -- made up; an hour moves the price by SWING, and it is drawn back to START a little
  {id = "rail", name = "Palmline Rail", start = 42, swing = 0.006, info = "Trains, calm"},
  {id = "power", name = "Keys Energy", start = 87, swing = 0.009, info = "Power stations"},
  {id = "food", name = "Sunny Fresh Foods", start = 23, swing = 0.010, info = "Supermarkets"},
  {id = "port", name = "Gulf Harbour Freight", start = 118, swing = 0.014, info = "Ships and containers"},
  {id = "film", name = "Neon Coast Pictures", start = 61, swing = 0.022, info = "Films, up and down"},
  {id = "tech", name = "Mangrove Labs", start = 9, swing = 0.035, info = "Software, wild"},
}
local HISTORY = 48                                -- hours a price is remembered
local TAXES = {["Leonida tax office"] = true, ["County"] = true, ["Motor vehicle office"] = true}
local LICENCES = {                                -- way: metres of the test; the aircraft's count only in the air
  car = {name = "Driving licence", letter = "D", fee = LICENCE_FEE, time = TEST_TIME, way = TEST_WAY, allows = "Cars, motorcycles", short = "Two minutes, 800 m",
         about = "The test: two minutes and 800 m without a crash, under 70 mph and without the police. At twelve points it is gone for a week."},
  boat = {name = "Boating licence", letter = "B", fee = 60, time = 120, way = 1200, allows = "Boats", missing = "no boating licence", short = "Two minutes, 1,200 m",
          about = "The test: two minutes and 1,200 m on the water without hitting anything. Without it, a fine when the police are after your boat."},
  pilot = {name = "Pilot licence", letter = "P", fee = 400, time = 180, way = 5000, allows = "Planes, helicopters", missing = "no pilot licence", short = "Three minutes, 5 km in the air",
           about = "The test: three minutes, 5 km of them in the air, and no crash. Without it, a fine when the police are after your aircraft."},
  gun = {name = "Gun permit", letter = "G", fee = 97, allows = "Carrying a gun", short = "A fee and a day",
         about = "Without it, an officer who searches your car and finds a gun writes a fine. No open fines and no conviction when you apply; the check of your past takes a day."},
}
local AMOUNTS = {100, 500, 1000, 2500, 5000, 10000, 20000}
local cfg
local who, my = nil, nil                          -- the character you play, and their money matters
local whose = "you"                               -- the same for the other parts: "jason", "lucia" or "you"
local minutes = tonumber(vh.store.get("minutes", 0)) or 0     -- game minutes since the last accounting
local lastClock, seenCash, seenBank, nextTick, nextCollect, nextSay, nextSave = nil, nil, nil, 0, 0, 0, 0
local readCash, readBank, readAt = nil, nil, 0    -- the reading of the last second, and when: only what stands still for a second counts
local ours, oursTill = 0, 0                       -- our own bookings that have not shown up in the wallet yet
local moving                                      -- a booking of the freeze on its way: {out, from, amount, till, strict}
-- One booking of ours in or out of the account is on its way at a time: my.sent = {out, from, amount, what}. It is data and is saved,
-- so a death or a crash can't lose it. ARRIVED[what.kind](what, got, amount) books what really came through; got = 0: nothing
-- did, and whatever was taken for it is put back.
local ARRIVED = {WHY = {bills = "Open bills", refund = "Tax return", trades = "Several trades in a day", loan = "Loan", repay = "Loan paid back", claim = "Car insurance"}}
local sentTill, strict = 0, false                 -- strict: after a load only the exact amount counts, the account may be another save's

local function me() return n("PLAYER::PLAYER_PED_ID") end
local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
local function round(v) return math.floor(v + 0.5) end
local function save() if who then vh.store.set("who_" .. who, my) end end
local function rate(by, why)                      -- the credit score, and what moved it
  local was = my.score
  my.score = clamp(my.score + by, 300, 850)
  if M and M.C then M.C.mark(my.score - was, why) end
end
local function mine(amount) ours, oursTill = ours + amount, vh.ticks() + 20000 end
local function owe()
  local sum = 0
  for _, b in ipairs(my and my.bills or {}) do sum = sum + b.left end
  return sum
end
local function late()
  for _, b in ipairs(my and my.bills or {}) do if b.age >= cfg.lateAfter then return true end end
  return false
end
local homes, homesAt, papersFine = 0, -99999, -1   -- what the homes you own are worth (event "homes")
local notary = {came = {sum = 0, till = 0}, went = {sum = 0, till = 0}}      -- what homes brought in or cost, not seen in the account yet
local function ownHome() return vh.ticks() - homesAt < 60000 and homes or 0 end
local leaseFrom = 0                               -- not before Home and sleep had time to say what you own
local function carOf() local p = me(); local v = p and n("PED::GET_VEHICLE_PED_IS_USING", p, false); return v and v ~= 0 and v or nil end
local function carKey(v) return string.format("%X", vh.model_key(v) or 0) end
local function carCount() local c = 0; for _ in pairs(my.cars) do c = c + 1 end return c end
local function high(v) local ok, h = pcall(n, "ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", v, false); return ok and type(h) == "number" and h or 0 end
local function vehicleKind(v)                     -- which licence it needs; the game does not say what flies, so what is up there does
  local ok, boat = pcall(n, "VEHICLE::IS_THIS_MODEL_A_BOAT", vh.model_key(v) or 0)
  if ok and boat == true then return "boat" end
  return high(v) > 20 and "pilot" or "car"
end
local function drives(v) return n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1) == me() end     -- in a cab nobody asks you for papers
local function life() return M and M.life(LIFE[cfg.life]) or LIFE[cfg.life] end      -- by the balance
local function monthly() return M ~= nil and M.monthly() end      -- a day counts as a month: rent, electricity and water come every day
local function per() return monthly() and " a day" or " a week" end
-- The gun permit out of the character's data and back. "since.gun" is the day of the one you show, a forged one too; "gunReal": a real one
-- lies under it.
local kept, keptAt = nil, -1e9                    -- the permit as Licence and wallet or Gun permits keeps it
local function keeper() return P and vh.ticks() - keptAt < 25000 and kept or nil end
local function permit()
  local fake, since = my.fake.gun == true, my.since.gun
  local p = P.read{have = since ~= nil and (not fake or my.gunReal == true), fake = fake, over = my.gunOver, check = my.gunDays, hold = my.gunHold, why = my.gunNote, age = since and my.days - since, ver = my.gunVer}
  if not my.gunVer and not P.empty(p) then P.touch(p, "economy") end      -- from before it was counted: it is somebody's, not nothing
  return p
end
local function keep(p, own)                       -- own: changed here, not taken over from the wallet
  local had = my.since.gun ~= nil and (not my.fake.gun or my.gunReal == true)
  if own then P.touch(p, "economy") end
  if p.have and not had then my.since.gun = my.days - p.age elseif p.have or p.fake then my.since.gun = my.since.gun or my.days else my.since.gun = nil end
  my.fake.gun, my.gunReal, my.gunDays, my.gunHold, my.gunNote, my.gunVer, my.gunOver = p.fake or nil, p.fake and p.have or nil, p.check, p.hold > 0 and p.hold or nil, p.why, p.ver, p.over
end
local function gunShown() return my.since.gun ~= nil and (my.fake.gun == true or not my.gunHold and not (my.gunOver and P.runs(vh.ticks()))) end      -- what an officer takes for a permit
local function papers()                           -- what a police officer would see now; mine: this car is in your name, forged: what is there is none
  local v = carOf()                               -- licence: the one for cars; kind and allowed: what you sit in now, and whether you may
  local kind = v and vehicleKind(v) or "car"
  local known = v and my.cars[carKey(v)] ~= nil or false
  local car = not cfg.duty or my.licence and my.suspended == 0
  local allowed = car
  if kind ~= "car" then allowed = not cfg.duty or my.since[kind] ~= nil end
  local school = M and cfg.duty and M.school()    -- the part Licence keeps the licences then; the cars stay here
  if school then
    local function has(k) return school.kinds[k] == "valid" end
    local fake, gun = my.licence and my.fake.car == true, my.since.gun ~= nil and my.fake.gun == true
    if P and type(school.permit) == "table" then gun = school.permit.fake == true end
    car = has("car") or fake
    return {licence = car, suspended = school.kinds.car == "suspended", kind = kind, allowed = kind == "car" and car or kind ~= "car" and has(kind), registered = known, insured = known and my.carInsured,
            gun = has("gun") or gun, forged = fake and not has("car"), forged_gun = gun and not has("gun"), mine = known, points = tonumber(school.points) or 0}
  end
  return {licence = car, suspended = my.suspended > 0, kind = kind, allowed = allowed,
          registered = not cfg.duty or known, insured = not cfg.duty or known and my.carInsured, gun = not cfg.duty or gunShown(),
          forged = cfg.duty and my.licence and my.fake.car == true, forged_gun = cfg.duty and my.since.gun ~= nil and my.fake.gun == true, mine = known, points = my.points}
end
local function mail(subject, text, app, path)     -- to the Mail app (Phone apps)
  vh.emit("mail", {from = "economy", sender = subject:match("^(.-): ") or "Bank", subject = subject:match(": (.+)$") or subject, text = text, app = app and "economy." .. app, path = path})
end
local function contract(id, sender, subject, words)  -- a new one: dated today, and a letter that leads to the paper
  my.signed[id] = my.days
  vh.emit("mail", {from = "economy", sender = sender, subject = subject, text = words .. " The paper is in your Documents.", app = "phone.docs", path = "d:economy" .. (id:find("^car:") and ".cars|" or "|") .. id})
end
local function say()
  local t = {owe = owe(), parts = my and my.rates and my.rates.left or 0}      -- parts: still to pay in instalments; owe is 0 then, and nothing is settled
  if my then
    t.papers, t.late, t.points, t.score, t.broke = papers(), late(), my.licence and my.points or 0, my.score, my.broke > 0
    t.lates = {}                                   -- which ones are late: a home is lost over its own mortgage only (home/estate.lua)
    for _, b in ipairs(my.bills) do if b.age >= cfg.lateAfter then t.lates[#t.lates + 1] = {from = b.from, what = b.what} end end
    -- for the part Licence, which takes them over: the day each was earned, false for none. A forged one is none.
    t.licences = {car = my.licence and not my.fake.car and (my.since.car or 0) or false, boat = my.since.boat or false, pilot = my.since.pilot or false,
                  gun = not my.fake.gun and my.since.gun or false, points = my.points, suspended = my.suspended, fines = false}
    for _, b in ipairs(my.bills) do if b.from == "Police" then t.licences.fines = true end end
    if P then t.licences.permit = permit(); t.licences.permit.who = whose end
    if M and M.school() then t.points = M.points() end
    if M then M.C.fields(t) end
  end
  if M then                                       -- the balance: factors for what work pays (pays: for each job), what life and shops cost
    local m = M.mode()
    t.pay, t.cost, t.pays, t.balance, t.shops = m.pay, m.cost, M.pays(), cfg.balance, m.shops
    t.rate = my and M.G and math.floor(M.G.rate()) or nil      -- dollars an hour of work lately
  end
  vh.emit("economy", t)
  if vh.has("phone_badge") then vh.phone_badge("bank", my and #my.bills or 0) end   -- the number on the bank's sign
end
local function minuteNow() return M and M.minute() or 0 end      -- when it was, for the page of the bookings
local function book(text)
  table.insert(my.book, 1, text)
  table.insert(my.bookAt, 1, minuteNow())
  my.book[9], my.bookAt[9] = nil, nil
  vh.log("economy: " .. text)
end
local function came(t, exact, at)                 -- what has come through of a booking sent AT, as far as the readings show
  local moved = readBank and (t.out and t.from - readBank or readBank - t.from) or 0
  if exact then return moved == t.amount and moved or 0 end
  if moved >= 1 then return math.min(moved, t.amount) end
  return readAt - at > 5000 and 0 or t.amount     -- only just sent: the game has taken it on
end
local function shift(t, got) my.seen = my.seen + (t.out and -got or got) end     -- the account as we know it, with our own booking
local function finish()                           -- another character, or switched off: nobody waits for what is on its way
  local t, m = my.sent, moving
  moving = nil
  if (t and strict or m and m.strict) and not readBank then return end      -- not one reading since a load: decided the next time
  my.sent, my.move = nil, nil
  local got = t and came(t, strict, sentTill - 15000) or 0
  if t then shift(t, got) end
  if t and ARRIVED[t.what.kind] then ARRIVED[t.what.kind](t.what, got, t.amount) end
  got = m and came(m, m.strict, m.till - 10000) or 0
  if m then shift(m, got) end
  if got > 0 and m.out then my.held, my.took = my.held + got, my.took + got
  elseif got > 0 then my.returned, my.held = my.again and 0 or got, math.max(0, my.held - got); my.again = nil; my.took = math.min(my.took, my.held) end
end
local function load(ped)
  local key = string.format("%X", vh.model_key(ped) or 0)
  if key == who then return end
  if my then finish() end
  save()
  who = key
  local name = tostring((vh.model_name(vh.model_key(ped) or 0)) or ""):lower()
  whose = name:find("lucia", 1, true) and "lucia" or name:find("jason", 1, true) and "jason" or "you"
  local s = vh.store.get("who_" .. key, nil)
  s = type(s) == "table" and s or {}
  local function whole(v) return math.floor(tonumber(v) or 0) end
  local put = type(s.put) == "table" and s.put or {}
  my = {bills = {}, nextBill = 1, book = {}, bookAt = {}, score = clamp(tonumber(s.score) and whole(s.score) or 600, 300, 850), loan = nil, broke = whole(s.broke),
        insured = s.insured == true, inToday = whole(s.inToday), outToday = whole(s.outToday), days = whole(s.days),
        cents = clamp(tonumber(s.cents) or 0, 0, 100), suspicion = clamp(whole(s.suspicion), 0, 200), frozen = whole(s.frozen), deposits = {}, put = {},
        held = math.max(0, whole(s.held)), returned = math.max(0, whole(s.returned)), again = s.again == true or nil, seen = whole(s.seen),
        stock = {}, terms = {}, since = {}, taxed = {}, taxToday = whole(s.taxToday), gunDays = math.max(0, whole(s.gunDays)), auto = s.auto ~= false,
        licence = s.licence == true, points = clamp(whole(s.points), 0, 99), suspended = whole(s.suspended), carInsured = s.carInsured == true, cars = {},
        signed = {}, assessed = {}, noflat = s.noflat == true or next(s) == nil and vh.better ~= nil and vh.better.fresh ~= nil and vh.better.fresh(), termNo = math.max(0, whole(s.termNo)), fake = {}}   -- signed: a contract -> the day it began
  -- took: how much of the held money the freeze took out of the account. Only that can "be there again" in a save from before the freeze;
  -- the rest is money the bank owes for another reason (a refund, a sale that did not fit). A store from before 1.1: all of it, as it was.
  my.took = tonumber(s.took) and math.min(my.held, math.max(0, whole(s.took))) or my.held
  for _, k in ipairs({"car", "gun"}) do my.fake[k] = type(s.fake) == "table" and s.fake[k] == true or nil end
  my.gunReal, my.gunHold, my.gunNote = s.gunReal == true or nil, whole(s.gunHold) > 0 and whole(s.gunHold) or nil, type(s.gunNote) == "string" and s.gunNote or nil
  my.gunVer = type(s.gunVer) == "table" and s.gunVer or nil
  for k, c in pairs(type(s.cars) == "table" and s.cars or {}) do if type(k) == "string" then my.cars[k] = tostring(c) end end
  for k, day in pairs(type(s.signed) == "table" and s.signed or {}) do if type(k) == "string" then my.signed[k] = whole(day) end end
  for i, a in ipairs(type(s.assessed) == "table" and s.assessed or {}) do
    if i <= 3 and type(a) == "table" then my.assessed[i] = {day = whole(a.day), income = whole(a.income), rate = whole(a.rate), tax = whole(a.tax), what = type(a.what) == "string" and a.what or nil} end
  end
  leaseFrom = vh.ticks() + 30000
  for _, f in ipairs(FUNDS) do my.put[f.id] = math.max(0, tonumber(put[f.id]) or 0) end
  for _, x in ipairs(STOCKS) do
    local h = type(s.stock) == "table" and s.stock[x.id]
    if type(h) == "table" and (tonumber(h.count) or 0) > 0 then my.stock[x.id] = {count = tonumber(h.count), paid = tonumber(h.paid) or 0} end
  end
  for _, t in ipairs(type(s.terms) == "table" and s.terms or {}) do
    if type(t) == "table" and whole(t.amount) > 0 then my.terms[#my.terms + 1] = {amount = whole(t.amount), now = tonumber(t.now) or whole(t.amount), days = math.max(1, whole(t.days)), rate = tonumber(t.rate) or 0, no = whole(t.no), part = clamp(tonumber(t.part) or 0, 0, 1)} end
  end
  for _, t in ipairs(my.terms) do if t.no < 1 then my.termNo = my.termNo + 1; t.no = my.termNo end end      -- from before they had a number
  for k in pairs(LICENCES) do my.since[k] = type(s.since) == "table" and tonumber(s.since[k]) and whole(s.since[k]) or nil end
  for i, t in ipairs(type(s.taxed) == "table" and s.taxed or {}) do if i <= 14 then my.taxed[i] = whole(t) end end
  for _, b in ipairs(type(s.bills) == "table" and s.bills or {}) do
    if whole(b.left) > 0 then
      my.bills[#my.bills + 1] = {id = whole(b.id) > 0 and whole(b.id) or my.nextBill, from = tostring(b.from), what = tostring(b.what), left = whole(b.left), paid = whole(b.paid), age = whole(b.age), kind = type(b.kind) == "string" and b.kind or nil, offence = type(b.offence) == "string" and b.offence or nil}
      for _, id in ipairs(type(b.offences) == "table" and b.offences or {}) do local x = my.bills[#my.bills] x.offences = x.offences or {} x.offences[#x.offences + 1] = tostring(id) end
      my.nextBill = math.max(my.nextBill, my.bills[#my.bills].id + 1)
    end
  end
  for i, t in ipairs(type(s.book) == "table" and s.book or {}) do if i <= 8 then my.book[i], my.bookAt[i] = tostring(t), type(s.bookAt) == "table" and tonumber(s.bookAt[i]) and whole(s.bookAt[i]) or 0 end end
  if type(s.loan) == "table" and whole(s.loan.left) > 0 then
    my.loan = {left = whole(s.loan.left), rate = tonumber(s.loan.rate) or 0.02, days = math.max(1, whole(s.loan.days)), amount = whole(s.loan.amount)}
  end
  if type(s.last) == "table" then my.last = {whole(s.last[1]), whole(s.last[2])} end
  if M then M.fresh(s) end
  local function way(t) return type(t) == "table" and whole(t.amount) > 0 and tonumber(t.from) and {out = t.out == true, from = whole(t.from), amount = whole(t.amount)} or nil end
  my.sent, my.move, strict, sentTill = way(s.sent), way(s.move), true, vh.ticks() + 15000
  if my.sent then my.sent.what = type(s.sent.what) == "table" and s.sent.what or {} end
  moving = my.move and {out = my.move.out, from = my.move.from, amount = my.move.amount, till = sentTill, strict = true} or nil
  seenCash, seenBank, readCash, readBank, ours, lastClock = nil, nil, nil, nil, 0, nil
end
-- The market: one for everybody, an hour of the game at a time.
local market = {}
do
  local s = vh.store.get("market", nil)
  s = type(s) == "table" and s or {}
  for _, x in ipairs(STOCKS) do
    local m = type(s[x.id]) == "table" and s[x.id] or {}
    local price = tonumber(m.price)
    market[x.id] = {price = price and price > 0 and price or x.start, hist = {}}
    for i, v in ipairs(type(m.hist) == "table" and m.hist or {}) do if i <= HISTORY and tonumber(v) then market[x.id].hist[i] = tonumber(v) end end
    if #market[x.id].hist == 0 then market[x.id].hist[1] = market[x.id].price end
  end
end
local function trade(hours)
  for _ = 1, math.min(hours, 48) do
    for _, x in ipairs(STOCKS) do
      local m = market[x.id]
      local luck = (math.random() + math.random() + math.random() - 1.5) * 2
      m.price = clamp(m.price * (1 + x.swing * luck + 0.002 * math.log(x.start / m.price) + 0.0002), x.start * 0.1, x.start * 12)
      m.hist[#m.hist + 1] = math.floor(m.price * 100 + 0.5) / 100
      if #m.hist > HISTORY then table.remove(m.hist, 1) end
    end
  end
  vh.store.set("market", market)
end
local function invested()
  local sum = 0
  for _, f in ipairs(FUNDS) do sum = sum + my.put[f.id] end
  for _, x in ipairs(STOCKS) do if my.stock[x.id] then sum = sum + my.stock[x.id].count * market[x.id].price end end
  for _, t in ipairs(my.terms) do sum = sum + t.now end
  return sum
end
local function wealth()                           -- wallet and account together; nil when one can't be read
  local c, b = vh.cash(), vh.has("bank") and vh.bank() or nil
  return c and b and c + b or nil
end
local function level()                            -- what everything costs: your setting, and more the richer you are
  local f = cfg.level / 100
  local w = cfg.grow and not monthly() and wealth() or nil
  if w then w = w + invested() end
  if w and w > 1000 then f = f * clamp(1 + 0.5 * math.log(w / 1000, 10), 1, 3) end
  return f
end

-- ---------------------------------------------------------------------------------------------------- bills
local function healthPrice() return round(PREMIUM * level() * (M and M.mode().cost or 1)) end     -- a day
local function settled(b)                         -- a fine that is paid is off the record. offences: those of an instalment plan that was broken off
  if b.offence then vh.emit("record_set", {id = b.offence, state = "paid"}) end
  for _, id in ipairs(b.offences or {}) do vh.emit("record_set", {id = id, state = "paid"}) end
end
local function paidFor(b, sum) if M and M.G then M.G.paid(b, sum) end end      -- for the book of the days
local function bill(from, what, amount, kind, offence)
  if not my then return end
  amount = math.floor(clamp(tonumber(amount) or 0, 0, 1000000))
  if amount < 1 then return end
  if kind == "medical" and my.insured then
    local paid = math.floor(amount * COVER)
    amount = amount - paid
    book(from .. ": the insurance pays $" .. paid)
  end
  if M then
    local left, by = M.C.covered(kind, from, amount)
    if left < amount then book(from .. ": the " .. by .. " pays $" .. amount - left) end
    amount = left
  end
  if amount < 1 then return save() end
  offence = type(offence) == "string" and offence or nil
  local into                                      -- the list never grows without end: joined with the newest bill that is no fine
  if #my.bills >= (offence and 40 or 20) then     -- a fine keeps a line of its own for longer: the record and the court know it by its number
    for i = #my.bills, 1, -1 do if not my.bills[i].offence then into = my.bills[i] break end end
    into = into or my.bills[#my.bills]
  end
  if into then
    into.left, into.what = into.left + amount, "several bills"
  else
    my.bills[#my.bills + 1] = {id = my.nextBill, from = from, what = what, left = amount, age = 0, kind = type(kind) == "string" and kind or nil, offence = type(offence) == "string" and offence or nil}
    my.nextBill = my.nextBill + 1
  end
  book(from .. ", " .. what .. ": $" .. amount)
  if TAXES[from] then my.taxToday = my.taxToday + amount end
  if from ~= "Living costs" and from ~= "Health insurance" then mail(from .. ": your bill, $" .. amount .. ": " .. what, (cfg.lateAfter == 2 and "Please pay within two days, after that it costs $" or "Please pay within " .. cfg.lateAfter .. " days, after that it costs $") .. cfg.lateFee .. " and interest.", "bank", "bills") end
  save()
  say()
end
local function payOff(part)                       -- the oldest first
  while part > 0 and my.bills[1] do
    local b = my.bills[1]
    local p = math.min(part, b.left)
    b.left, b.paid, part = b.left - p, (b.paid or 0) + p, part - p
    paidFor(b, p)
    if b.left <= 0 then
      if b.age < cfg.lateAfter then rate(2, "bills paid in time") end
      settled(b)
      table.remove(my.bills, 1)
    end
  end
end
local function paying()                           -- bills are being paid from the account just now: nobody pays them a second time
  if not (my and my.sent and my.sent.what.kind == "bills") then return false end
  return true
end
local function collect(keep, loud)
  local sum = owe()
  if paying() then return loud and vh.notify("Economy: a transfer for your bills is on its way") end
  if sum <= 0 then return loud and vh.notify("Economy: nothing is open") end
  local cash = vh.cash()
  local part = cash and math.floor(math.min(sum, cash - keep, 20000)) or 0
  if part < 1 then return loud and vh.notify("Economy: there is no cash in your wallet") end
  local ok, why = vh.cash_take(part, "Open bills")
  if not ok then return loud and vh.notify("Economy: not paid - " .. tostring(why)) end
  mine(-part)
  payOff(part)
  local open = owe()
  book("paid $" .. part .. (open > 0 and ", still open $" .. open or ", nothing open"))
  if cfg.tell or loud then vh.notify("Economy: $" .. part .. " for your bills" .. (open > 0 and ", $" .. open .. " still open" or ", all paid")) end
  save()
  say()
end

-- Sales tax and small fees: at once from the wallet, seen each time. Not enough cash: a bill.
local function extra(from, what, amount)
  if amount < 1 then return end
  if ours == 0 and amount <= 20000 and vh.cash_take(amount, what) then      -- more than that at once is no payment for a wallet: a bill
    mine(-amount)
    book(from .. ", " .. what .. ": $" .. amount)
    paidFor({from = from}, amount)
    if TAXES[from] then my.taxToday = my.taxToday + amount end
    save()
    if cfg.tell then vh.notify(what .. ": $" .. amount) end
  else bill(from, what, amount) end
end
do                                                -- the town meeting may want a lower sales tax until a day (City services, "town_rule"): two points less
  local till
  vh.on("town_rule", function(_, v) if type(v) == "table" then till = v.id == "tax" and tonumber(v.till) or nil end end)
  vh.on("town_rule_ask", function() vh.emit("town_rule_obey", {from = "economy", ids = {"tax"}}) end)
  function TAXES.rate() return till and TAXES.day and till >= TAXES.day() and math.max(0, cfg.sales - 2) or cfg.sales end
end
local function salesTax(spent)
  local rate = TAXES.rate()
  if rate <= 0 then return end
  local exact = spent * rate / 100 + my.cents        -- cents add up until they make a dollar
  local whole = math.floor(exact + 1e-6)
  my.cents = math.max(0, exact - whole)
  extra("Leonida tax office", string.format("Sales tax, %d %% of $%d", rate, spent), whole)
end
-- The bank looks at what is paid in: one large deposit, or several that stay just under the line.
local WATCH = {0, 1, 1.8}
local function paidIn(amount)
  local f = WATCH[cfg.watch]
  if f == 0 or amount < 1000 or my.frozen > 0 then return end
  local d = my.deposits
  d[#d + 1] = {day = my.days, amount = amount}
  if #d > 30 then table.remove(d, 1) end
  local many, sum = 0, 0
  for _, x in ipairs(d) do sum = sum + x.amount; if x.amount >= 2500 and x.amount < REPORT then many = many + 1 end end
  local plus = 0
  if amount >= REPORT then plus = 40 + math.min(40, amount // 25000 * 10)
  elseif many >= 3 and amount >= 2500 then plus = 35 end
  if sum >= 50000 then plus = plus + 15 end
  if plus == 0 then return end
  my.suspicion = math.min(200, my.suspicion + round(plus * f))
  vh.log(string.format("economy: deposit of %d, %d in three days, suspicion %d", amount, sum, my.suspicion))
  if my.suspicion >= 100 then
    my.frozen = FROZEN_DAYS
    if M then M.frozen(sum) end
    book("the bank investigates your deposits: everything frozen for " .. FROZEN_DAYS .. " days")
    mail("Bank: your account is frozen", "Your deposits do not fit what we know of you. We look into them for " .. FROZEN_DAYS .. " days. Until then nothing goes out and nothing is invested. What is held comes back afterwards." .. (M and " If you can show where the money came from, it goes faster." or ""), "bank", M and "frozen" or nil)
    vh.notify("Bank: where does all this money come from? Your account is frozen for " .. FROZEN_DAYS .. " days while we look into it")
  elseif my.suspicion >= 50 then vh.notify("Bank: your deposits have been reported. More of them and we have to look into it") end
  save()
end

-- The freeze: while the bank investigates, the money in the game's account is held here. Only what the account really lost or
-- got back counts, read from the game after each booking.
local nextMove, fresh = 0, true                   -- fresh: just loaded or respawned, the account may be another save's
local function transferStart(out, amount, what)   -- why not, or nil when it is on its way
  if my.sent or moving then return "The last transfer is still on its way" end
  if amount < 1 then return "There is nothing to pay" end
  if amount > 2000000 then return "The bank moves $2,000,000 at a time" end
  local b = vh.has("bank") and vh.bank() or nil
  if not b or not vh.has(out and "bank_take" or "bank_add") then return "The account can't be reached" end
  local ok, why
  local text = tostring(what.name or what.to or ARRIVED.WHY[what.kind] or "Bank")      -- for the account book
  if out then ok, why = vh.bank_take(amount, text) else ok, why = vh.bank_add(amount, text) end
  vh.log("economy: transfer " .. (out and "out " or "in ") .. amount .. ": " .. tostring(why))
  if not ok then return tostring(why) end
  my.sent, sentTill, strict = {out = out, from = b, amount = amount, what = what}, vh.ticks() + 15000, false
  save()
end
local function transferTick(now, b)
  local t = my.sent
  if not t then return end
  local moved = t.out and t.from - b or b - t.from
  local there = moved >= 1
  if strict then there = moved == t.amount end
  if not there and now <= sentTill then return end
  local got = there and math.min(moved, t.amount) or 0
  my.sent = nil
  if got < t.amount then vh.log("economy: the transfer brought " .. got .. " of " .. t.amount) end
  -- What came in or went out besides it in the same moment stays income or spending.
  seenBank = seenBank and seenBank + (t.out and -got or got) or b
  shift(t, got)
  if ARRIVED[t.what.kind] then ARRIVED[t.what.kind](t.what, got, t.amount) end
  save()
end
local function freezeTick(now, b)
  if my.sent then return end
  if moving then
    local moved = moving.out and moving.from - b or b - moving.from
    if moved < 1 or moving.strict and moved ~= moving.amount then
      if now > moving.till then
        moving, my.move, nextMove = nil, nil, now + 60000
        vh.log("economy: the bank booking did not arrive, next try in a minute")
      end
      return
    end
    moved = math.min(moved, moving.amount)         -- what you spent or got in the same moment is not the bank's
    if moving.out then
      my.held, my.took = my.held + moved, my.took + moved
      book("the bank holds $" .. my.held .. " of your account")
      vh.notify("Bank: your account is frozen, $" .. my.held .. " is held until the investigation is over")
    else
      my.held, my.returned = math.max(0, my.held - moved), my.again and 0 or moved      -- again: it came through the row "Pay the last held money back again", which works once
      if my.held < 1 then my.again = nil end
      my.took = math.min(my.took, my.held)
      book("the bank paid back $" .. moved)
      vh.notify("Bank: $" .. moved .. " is back in your account. Save the game")
    end
    shift(moving, moved)
    moving, my.move, seenBank = nil, nil, b
    return save()
  end
  if fresh then
    fresh = false
    if my.took > 0 and b > 1 and b - my.seen >= my.took then    -- a save from before the freeze: the money is there again
      vh.log("economy: this save still has the held money (" .. b .. "), " .. my.took .. " forgotten")
      my.held, my.took = my.held - my.took, 0      -- what the bank owes for another reason was never in that account: it stays owed
    end
  end
  if now < nextMove or not vh.has("bank_take") then return end
  local out = my.frozen > 0
  if out and (not cfg.seize or b <= 1) or not out and my.held < 1 then return end
  local ok, why
  local amount = math.min(2000000, out and b - 1 or my.held)
  if out then ok, why = vh.bank_take(amount, "Held by the bank") else ok, why = vh.bank_add(amount, "Paid back by the bank") end
  vh.log("economy: " .. (out and "freeze: " or "pay back: ") .. tostring(why))
  if ok then
    moving = {out = out, from = b, amount = amount, till = now + 10000}
    my.move = {out = out, from = b, amount = amount}
    save()
  else nextMove = now + 30000 end
end
local function release()
  if not my then return end
  my.frozen, my.suspicion, my.deposits, nextMove = 0, 20, {}, 0
  save()
  vh.notify(my.held > 0 and "Bank: the investigation is closed, $" .. my.held .. " comes back in a moment" or "Bank: your money is free")
end

-- A flat: your own home, a rented one by your lifestyle, or none after you gave notice (Documents on the phone).
local function rents() return life()[3] > 0 and not my.noflat and ownHome() == 0 end
local function leaseCheck(now)
  if now < leaseFrom then return end
  if not rents() then my.signed.lease = nil
  elseif not my.signed.lease then contract("lease", "Landlord", "your rental contract", "Welcome. The rent is $" .. round(life()[3] * level()) .. per() .. " at today's prices."); save() end
end

local record, recordAt = nil, -1e9                -- what the police have about you, for the gun permit
vh.on("record", function(_, v) if type(v) == "table" then record, recordAt = v, vh.ticks() end end)
local function past() if P and record and vh.ticks() - recordAt < P.FRESH and (record.who == nil or record.who == whose) then return record end end

-- ---------------------------------------------------------------------------------------------------- a new day
local function newDay()
  my.days = my.days + 1
  local f, notes, wasLate = level(), {}, false
  for _, b in ipairs(my.bills) do
    b.age = b.age + 1
    if b.age == cfg.lateAfter then
      b.left, wasLate = b.left + cfg.lateFee, true
      rate(-15, b.from .. ", a late bill")
      notes[#notes + 1] = b.from .. " is late: $" .. cfg.lateFee .. " fee"
      mail(b.from .. ": last reminder: " .. b.what, "This bill is late. We added $" .. cfg.lateFee .. ", it is $" .. b.left .. " now and grows every day.", "bank", "bills")
    elseif b.age > cfg.lateAfter then
      b.left, wasLate = math.max(b.left, math.min(MOST_OWED, b.left + math.ceil(b.left * cfg.interest / 100))), true      -- it stops growing: past the largest whole number the day could not be counted
      rate(-4, "bills that stay late")
    end
  end
  if not wasLate then rate(3, "a day without a late bill") end
  if my.broke > 0 then my.broke = my.broke - 1 end
  -- investments: the game's own days are the market's days, as far as they were lived and not slept away
  local profit, lived = 0, M and M.lived() or 1
  for _, i in ipairs(FUNDS) do
    local have = my.put[i.id]
    if have > 0 then
      local r = i.mean * lived + (i.swing > 0 and i.swing * (math.random() + math.random() + math.random() - 1.5) * 1.6 or 0)
      my.put[i.id] = have * (1 + r)
      profit = profit + have * r
    end
  end
  for i = #my.terms, 1, -1 do
    local t = my.terms[i]
    t.part = (t.part or 0) + lived                 -- its days are whole ones: a night slept away makes it wait, not smaller
    if t.part > 0.99 then
      t.part = 0
      profit = profit + t.now * t.rate
      t.now, t.days = t.now * (1 + t.rate), t.days - 1
    end
    if t.days <= 0 then
      my.put.savings = my.put.savings + t.now
      table.remove(my.terms, i)
      my.signed["term" .. t.no] = nil
      mail("Bank: your fixed deposit is ready", string.format("%d dollars have become %d. The money is in your savings now.", t.amount, t.now // 1), "invest", "fund:savings")
    end
  end
  if P or my.gunDays > 0 then
    local what
    if not P then
      my.gunDays = my.gunDays - 1
      if my.gunDays == 0 then what, my.since.gun, my.fake.gun = "granted", my.days, nil end
    elseif not keeper() then                      -- else the wallet counts the days
      local p = permit()
      what = P.day(p, past())
      if what then keep(p, true) end
    end
    if what == "back" then
      local subject, text, notice = P.back()
      book("gun permit valid again")
      mail("Motor vehicle office: " .. subject, text, "papers", "licence:gun")
      vh.notify(notice)
    elseif what == "granted" then
      book("gun permit granted")
      mail("Motor vehicle office: your gun permit", "Your past was checked and nothing speaks against it. The permit is in your Licences.", "papers", "licence:gun")
      vh.notify("Motor vehicle office: your gun permit is granted")
    end
  end
  if math.abs(profit) >= 1 then notes[#notes + 1] = string.format("investments %s$%d", profit < 0 and "-" or "+", math.floor(math.abs(profit))) end
  if cfg.fees and my.days % 7 == 0 and (vh.has("bank") and vh.bank() or 0) + invested() < FREE_FROM then bill("Bank", "account fee, one week", ACCOUNT_FEE) end
  my.suspicion = math.max(0, my.suspicion - 10)
  for i = #my.deposits, 1, -1 do if my.days - my.deposits[i].day > 3 then table.remove(my.deposits, i) end end
  if my.frozen > 0 then
    my.frozen = my.frozen - 1
    if my.frozen == 0 then
      my.suspicion, my.deposits = 20, {}
      book("the bank has closed its investigation, your money is free again")
      vh.notify("Bank: the investigation is over, your money is free again")
    end
  end
  local income = M and M.taxable() or my.inToday
  local tax = M and M.X.newDay(income) or round(income * cfg.tax / 100)
  if tax > 0 and not M then
    table.insert(my.assessed, 1, {day = my.days, income = math.floor(income), rate = cfg.tax, tax = tax})
    my.assessed[4] = nil
    bill("Leonida tax office", string.format("%d %% of $%d", cfg.tax, income), tax)
  end
  local L, day = life(), my.days % 7              -- the week: every bill has its day
  local month = monthly()
  local time = month and "one month" or "one week"
  local food = round(L[2] * f)
  if food > 0 and (not vh.better or not vh.better.open or vh.better.open("job")) then bill("Living costs", "food and phone", food) end
  local home = ownHome()
  local flat = home > 0 or not my.noflat
  if (day == 0 or month) and rents() then bill("Landlord", "rent, " .. time, round(L[3] * f)) end
  if (day == 2 or month) and L[4] > 0 and flat then bill("Leonida Power", "electricity, " .. time, round(L[4] * f * (0.8 + math.random() * 0.5))) end
  if (day == 4 or month) and L[5] > 0 and flat then bill("City water", "water, " .. time, round(L[5] * f * (0.9 + math.random() * 0.2))) end
  if day == 5 and carCount() > 0 then
    bill("Motor vehicle office", "road tax for " .. carCount() .. (carCount() == 1 and " car" or " cars"), ROAD_TAX * carCount())
    if my.carInsured then bill("Car insurance", "one week", round((M and M.premium() or CAR_INSURANCE) * carCount() * (1 + (M and M.points() or my.points) * 0.05))) end
  end
  if day == 6 and home > 0 then bill("County", "property tax, one week", round(home * PROPERTY_TAX)) end
  if my.suspended > 0 then
    my.suspended = my.suspended - 1
    if my.suspended == 0 then my.points = 0; notes[#notes + 1] = "you may drive again" end
  elseif my.points > 0 and day == 0 then my.points = my.points - 1 end
  if my.insured then bill("Health insurance", "one day", healthPrice()) end
  if my.loan then
    local l = my.loan
    local part, interest = math.ceil(l.left / l.days), math.ceil(l.left * l.rate)
    l.left, l.days = l.left - part, math.max(1, l.days - 1)
    if l.left <= 0 then my.loan = nil; notes[#notes + 1] = "the last instalment of your loan" end
    bill("Bank", "loan, instalment and interest", part + interest)
  end
  if cfg.tell then
    vh.notify(string.format("Economy: day %d. In $%d, out $%d, open bills $%d%s", my.days, my.inToday, my.outToday, owe(),
                            #notes > 0 and ". " .. table.concat(notes, ", ") or ""))
  end
  vh.log(string.format("economy: day %d: in %d, out %d, open %d, score %d, level %.2f", my.days, my.inToday, my.outToday, owe(), my.score, f))
  if M then M.newDay() end
  my.last = {math.floor(my.inToday), math.floor(my.outToday)}
  my.taxed[#my.taxed + 1], my.taxToday = my.taxToday, 0
  if #my.taxed > 14 then table.remove(my.taxed, 1) end
  my.inToday, my.outToday = 0, 0
  save()
  say()
end

-- ---------------------------------------------------------------------------------------------------- the bank
local function limit()
  if my.broke > 0 or my.score < 500 then return 0 end
  return my.score < 580 and 1000 or my.score < 680 and 2500 or 5000
end
local function rateNow() return my.score >= 740 and 0.01 or my.score >= 640 and 0.02 or 0.035 end
local function borrow(at)                         -- at: chosen on the phone, else the row of the page
  if not my then return end
  local amount = LOANS[at or cfg.loan]
  if my.loan then return vh.notify("Bank: you still have a loan of $" .. my.loan.left) end
  if my.frozen > 0 then return vh.notify("Bank: no loan while your account is under investigation") end
  if my.broke > 0 then return vh.notify("Bank: no loan for " .. my.broke .. " more days after your bankruptcy") end
  if M and M.warrant() then return vh.notify("Bank: no loan while the police are looking for you") end
  if late() then return vh.notify("Bank: no loan while you have late bills") end
  if amount > limit() then
    return vh.notify("Bank: with a credit score of " .. my.score .. " you get " .. (limit() > 0 and "$" .. limit() .. " at most" or "nothing"))
  end
  local ok, why = vh.cash_add(amount, "Loan")
  if not ok then return vh.notify("Bank: not paid out - " .. tostring(why)) end
  mine(amount)
  my.loan = {left = amount, rate = rateNow(), days = LOAN_DAYS, amount = amount}
  contract("loan", "Bank", "your loan agreement", string.format("$%d for %d days at %.1f %% a day.", amount, LOAN_DAYS, my.loan.rate * 100))
  book(string.format("loan of $%d, %d days, %.1f %% interest a day", amount, LOAN_DAYS, my.loan.rate * 100))
  vh.notify("Bank: $" .. amount .. " in your wallet. The first instalment comes tomorrow")
  save()
end
local function repay()
  if not my or not my.loan then return vh.notify("Bank: you have no loan") end
  local left = my.loan.left
  local ok, why = vh.cash_take(left, "Loan paid back")
  if not ok then return vh.notify("Bank: not paid - " .. tostring(why)) end
  mine(-left)
  my.loan = nil
  rate(10, "a loan paid back early")
  book("loan paid back, $" .. left)
  vh.notify("Bank: your loan is paid back")
  save()
end
local function insure(car, on)                    -- health or car insurance, on or off
  local no = car and on and M and M.W and M.W.why()
  if no then return vh.notify("Car insurance: " .. no:sub(1, 1):lower() .. no:sub(2)) end
  if car then my.carInsured = on else my.insured = on end
  if not on then my.signed[car and "carins" or "health"] = nil
  elseif car then contract("carins", "Car insurance", "your policy", "All cars registered in your name are insured from today.")
  else contract("health", "Health insurance", "your policy", "We pay 80 % of your medical bills from today.") end
  save()
  say()
end
local function invest()
  if not my then return end
  local f, amount = FUNDS[cfg.fund], AMOUNTS[cfg.amount]
  if my.frozen > 0 then return vh.notify("Bank: frozen for " .. my.frozen .. " more days") end
  if owe() > 0 then return vh.notify("Bank: pay your open bills first") end
  local ok, why = vh.cash_take(amount, f.name)
  if not ok then return vh.notify("Bank: not paid in - " .. tostring(why)) end
  mine(-amount)
  my.put[f.id] = my.put[f.id] + amount
  if receipts then receipts.bought("fund", amount, f.name, {id = f.id, sum = amount}) end
  book(f.name .. ": $" .. amount .. " paid in")
  vh.notify(string.format("Bank: $%d in %s, now $%d", amount, f.name, my.put[f.id] // 1))
  paidIn(amount)
  save()
end
local function cashOut()
  if not my then return end
  local f = FUNDS[cfg.fund]
  if my.frozen > 0 then return vh.notify("Bank: frozen for " .. my.frozen .. " more days") end
  local amount = math.floor(math.min(AMOUNTS[cfg.amount], 5000, my.put[f.id]))   -- the game pays in $5,000 at a time
  if amount < 1 then return vh.notify("Bank: there is nothing in " .. f.name) end
  local ok, why = vh.cash_add(amount, f.name)
  if not ok then return vh.notify("Bank: not paid out - " .. tostring(why)) end
  mine(amount)
  my.put[f.id] = my.put[f.id] - amount
  if receipts then receipts.sold("fund", amount, f.name, {id = f.id, sum = -amount}) end
  book(f.name .. ": $" .. amount .. " paid out")
  vh.notify(string.format("Bank: $%d from %s, $%d left", amount, f.name, my.put[f.id] // 1))
  save()
end
local function bankrupt()
  if not my then return end
  local all = M and M.C.debts() or owe() + (my.loan and my.loan.left or 0)
  if my.sent then return vh.notify("Economy: wait until your transfer has arrived") end
  if all < 2000 then return vh.notify("Economy: bankruptcy is for debts of $2,000 or more, you have $" .. all) end
  local cash = vh.cash()
  if not cash then return vh.notify("Economy: your wallet can't be read just now") end
  cash = math.floor(math.min(cash, 20000))
  if cash > 0 then
    local ok, why = vh.cash_take(cash, "Bankruptcy")
    if not ok then return vh.notify("Economy: not now - " .. tostring(why)) end
    mine(-cash)
  end
  for _, b in ipairs(my.bills) do settled(b) end
  my.bills, my.loan, my.broke = {}, nil, 10
  rate(300 - my.score, "bankruptcy")
  my.rates, my.plan, my.force, my.garnish = nil, nil, 0, 0
  for _, f in ipairs(FUNDS) do my.put[f.id] = 0 end
  my.stock, my.terms = {}, {}
  if M then M.L.broke() end
  book("bankruptcy: $" .. all .. " of debt gone, and $" .. cash .. " from your wallet")
  vh.notify("Economy: you are bankrupt. The debts are gone, so is your cash, and no bank trusts you for ten days")
  save()
  say()
end

-- ---------------------------------------------------------------------------------------------------- car and licence
local test                                        -- a test: {kind, car, till, way, last, speed}
local function calm() local p = me(); return p and (n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0) == 0 end
local function registerKey(key, name)            -- one you sit in, or one you have bought
  if my.cars[key] or carCount() >= 20 then return false end
  my.cars[key] = name
  bill("Motor vehicle office", "registration", REGISTER)
  contract("car:" .. key, "Motor vehicle office", "your registration", "The car is registered in your name.")
  vh.notify("Motor vehicle office: " .. name .. " is registered, $" .. REGISTER)
  save()
  say()
  return true
end
local function register()
  local v = my and carOf()
  if not v then return vh.notify("Motor vehicle office: sit in the car you want to register") end
  local key = carKey(v)
  if my.cars[key] then return vh.notify("Motor vehicle office: this car is registered already") end
  if n("VEHICLE::IS_VEHICLE_STOLEN", v) then return vh.notify("Motor vehicle office: this car is reported stolen") end
  if carCount() >= 20 then return vh.notify("Motor vehicle office: 20 cars are the limit") end
  registerKey(key, tostring((vh.model_name(vh.model_key(v))) or "car"))
end
local function unregister()
  local v = my and carOf()
  local key = v and carKey(v)
  if not key or not my.cars[key] then return vh.notify("Motor vehicle office: sit in one of your registered cars") end
  my.cars[key], my.signed["car:" .. key] = nil, nil
  vh.notify("Motor vehicle office: the car is no longer registered")
  save()
  say()
end
local function startTest(kind)
  kind = LICENCES[kind] and kind or "car"
  local l = LICENCES[kind]
  if not my or test then return end
  if M and M.school() then return vh.notify("Motor vehicle office: the driving school does the tests now") end
  if kind ~= "car" then
    local v = carOf()
    if my.since[kind] then return vh.notify(l.name .. ": you have it") end
    if not v then return vh.notify(l.name .. ": sit at the controls first") end
    if kind == "boat" and vehicleKind(v) ~= "boat" then return vh.notify(l.name .. ": this is no boat") end
    bill("Motor vehicle office", "test, " .. l.name:lower(), l.fee)
    test = {kind = kind, car = v, till = vh.ticks() + l.time * 1000, way = 0, speed = 0}
    return vh.notify(l.name .. ": the test runs. " .. l.short .. ", without a crash and without the police")
  end
  if my.suspended > 0 then return vh.notify("Driving test: your licence is suspended for " .. my.suspended .. " more days") end
  if my.licence and not my.fake.car then return vh.notify("Driving test: you have a licence") end
  local v = carOf()
  if not v then return vh.notify("Driving test: sit in a car first") end
  bill("Motor vehicle office", "driving test", LICENCE_FEE)
  test = {kind = "car", car = v, till = vh.ticks() + TEST_TIME * 1000, way = 0, speed = 0}
  vh.notify(M and cfg.rules and "Driving test: two minutes, at least 800 m. Mind the speed limit, red lights and your lane, three mistakes are too many. At the end you park"
            or "Driving test: drive for two minutes, at least 800 m, without a crash, not too fast and without the police")
end
local function gunWhy()                           -- why you cannot apply for the gun permit now
  local fines = false
  for _, b in ipairs(my.bills) do fines = fines or b.from == "Police" end
  if P then return P.against(permit(), {wanted = not calm(), fines = fines, record = past()}) end
  return fines and "Pay your fines first" or not calm() and "Not while the police are after you" or nil
end
local function applyGun()
  if not my or my.since.gun and not my.fake.gun or my.gunDays > 0 then return end
  if keeper() then return vh.notify("Motor vehicle office: apply for the gun permit in your wallet") end
  local why = gunWhy()
  if why then return vh.notify("Motor vehicle office: " .. why) end
  bill("Motor vehicle office", "gun permit", LICENCES.gun.fee)
  if P then local p = permit(); p.check = 1; keep(p, true) else my.gunDays = 1 end
  save()
  vh.notify("Motor vehicle office: we check your past. You hear from us with the next accounting")
end
if P then
  local function heard(event, v)                  -- the wallet, or Gun permits, says how the permit stands; what is newer counts
    if type(v) ~= "table" or type(v.permit) ~= "table" then return end
    if event == "gun_law" then P.hear(v, vh.ticks()) end
    kept, keptAt = P.read(v.permit), vh.ticks()
    if not my or v.permit.who ~= whose then return end
    local p, other = P.join(permit(), P.read(v.permit))
    if other then keep(p); save() end
    if v.off == true then kept = nil end           -- the last word of Gun permits: we go on alone
  end
  vh.on("licence", heard)
  vh.on("gun_law", heard)
  local function withdraw(v)
    local p = permit()
    local how = P.suspend(p, v.suspend, v.why)
    if not how then return end
    keep(p, true)
    if how == "letter" then
      local subject, text, notice = P.withdrawn(p)
      book("gun permit withdrawn for " .. p.hold .. " days")
      mail("Motor vehicle office: " .. subject, text, "papers", "licence:gun")
      vh.notify(notice)
    end
    save()
    say()
  end
  vh.on("licence_set", function(_, v)             -- the court or the police take it away; the driving licence goes by points here
    if type(v) ~= "table" or v.kind ~= "gun" or not my or vh.has("mission") and vh.mission() == true then return end
    if P.runs(vh.ticks()) then return end
    if not keeper() then return withdraw(v) end
    local heard, of = keptAt, whose               -- the wallet does it and says so, at the latest after ten seconds. Not a word: it was just switched off
    vh.after(12000, function() if my and whose == of and keptAt == heard then kept = nil; withdraw(v) end end)
  end)
end
local function endTest(ok, why)
  local kind = test and test.kind or "car"
  local l = LICENCES[kind]
  if test and test.spot then vh.emit("guide_off", {from = "economy"}) end
  test = nil
  if ok then
    my.since[kind] = my.days
    mail("Motor vehicle office: congratulations", "You passed. Your licence is in the Licences app on your phone. Have a safe journey.", "papers", "licence:" .. kind)
    if cfg.card and vh.has("phone_app") then vh.notify("Motor vehicle office: your licence is on your phone") end
  end
  if kind ~= "car" then
    if ok then book(l.name:lower() .. ": test passed"); save(); say() end
    return vh.notify(l.name .. ": " .. why)
  end
  if ok then my.licence, my.points, my.fake.car = true, 0, nil; book("driving test passed"); save(); say() end
  vh.notify("Driving test: " .. why)
end
local function tickTest(now)
  local ped = me()
  if carOf() ~= test.car then return endTest(false, "failed, you left the car") end
  if n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) > 0 then return endTest(false, "failed, the police are after you") end
  local speed = n("ENTITY::GET_ENTITY_SPEED", test.car)
  local l = LICENCES[test.kind]
  if test.kind ~= "pilot" or high(test.car) > 8 then test.way = test.way + speed end
  if test.speed - speed > 9 then return endTest(false, "failed, that was a crash") end
  if test.kind == "car" and speed > 31 then return endTest(false, "failed, much too fast") end     -- 70 mph
  test.speed = speed
  if test.kind == "car" and M and cfg.rules then   -- as at a real test: the examiner writes down mistakes, and at the end you park
    local why = M.mistakes(test, now)
    if why then return endTest(false, why) end
    if test.spot and M.parked(test.car, test.spot) then return endTest(true, "passed. Here is your licence") end
    if test.spot and now >= test.till then return endTest(false, "failed, you did not park") end
    test.spot = test.spot or now >= test.till and test.way >= l.way and M.parkingSpot(test.car) or nil
    if test.spot and not test.told then
      test.told, test.till = true, now + 90000
      vh.emit("guide_to", {from = "economy", name = "Parking", x = test.spot.x, y = test.spot.y, z = test.spot.z})
      return vh.notify("Driving test: well driven. Now park at the arrow, along the road, within 90 seconds")
    end
    if test.spot then return end
  end
  if now >= test.till then
    if test.way >= l.way then endTest(true, "passed. Here is your licence") else endTest(false, test.kind == "car" and "failed, you hardly drove" or "failed, that was not far enough") end
  end
end
vh.on("points", function(_, v)                    -- from the police: points on the licence
  if not my or not my.licence or type(v) ~= "table" or M and M.school() then return end
  my.points = clamp(my.points + math.floor(tonumber(v.points) or 0), 0, 99)
  if my.points >= POINTS_OUT and my.suspended == 0 then
    my.suspended = SUSPENDED_DAYS
    book("licence suspended for " .. SUSPENDED_DAYS .. " days")
    mail("Motor vehicle office: licence suspended", my.points .. " points are too many. You may not drive for " .. SUSPENDED_DAYS .. " days. Whoever drives without a licence pays a fine each time.", "papers", "licence:car")
    vh.notify("Motor vehicle office: " .. my.points .. " points. Your licence is suspended for " .. SUSPENDED_DAYS .. " days")
  end
  save()
  say()
end)
-- Papers from the back room: they look like any other, only the page of the licence says what they are. An officer who looks closely
-- (one of four, Police Supremacy) takes them away.
local function sender(v)                          -- the kind of paper an event is about; the character's own data is loaded first
  local ped = type(v) == "table" and me()
  if ped then load(ped) end
  return my and type(v) == "table" and (v.what == "car" or v.what == "gun") and v.what or nil
end
vh.on("forged", function(_, v)
  local what = sender(v)
  if what == "car" and not (my.licence and my.suspended == 0) then
    my.licence, my.points, my.suspended, my.since.car, my.fake.car = true, 0, 0, my.days, true
  elseif what == "gun" and P then
    local p = permit()
    if keeper() or not P.forged(p) then return end
    keep(p, true)
  elseif what == "gun" and not my.since.gun then my.since.gun, my.gunDays, my.fake.gun = my.days, 0, true
  else return end
  vh.log("economy: a forged paper: " .. what)
  save()
  say()
end)
vh.on("forged_found", function(_, v)
  local what = sender(v)
  if not what or not my.fake[what] or what == "gun" and keeper() then return end      -- the wallet takes it away and tells us
  if what == "gun" and P then local p = permit(); p.fake = false; keep(p, true)
  else my.fake[what], my.since[what] = nil, nil end
  if what == "car" then my.licence, my.points = false, 0 end
  book(LICENCES[what].name:lower() .. " taken away, it was forged")
  if not (M and M.school()) then mail("Motor vehicle office: a forged paper", "The " .. LICENCES[what].name:lower() .. " you showed was never issued by us. It has been destroyed. The real one is still to be had, the usual way.", "papers", "licence:" .. what) end      -- else the school writes
  save()
  say()
end)
vh.on("points_gone", function(_, v)
  local by = type(v) == "table" and math.floor(tonumber(v.points) or 0) or 0
  if not my or by < 1 or my.points < 1 then return end
  my.points = math.max(0, my.points - by)
  save()
  say()
end)
vh.on("day_ask", function(_, v)                   -- the morning report of Home and sleep; peek: only a look at it
  if not my then return end
  if type(v) == "table" and v.peek then
    return vh.emit("day_line", {from = "Money", text = my.frozen > 0 and "account frozen" or owe() == 0 and "no open bills" or "bills $" .. owe() .. (late() and ", late" or "")})
  end
  local y = my.last                               -- {in, out} of the day before
  vh.emit("day_line", {from = "Money", text = (y and string.format("last day in $%d, out $%d, ", y[1], y[2]) or "") .. "open bills $" .. owe() ..
    (late() and ", some are late" or "") .. (my.frozen > 0 and ", account frozen" or "")})
end)
vh.on("homes", function(_, v) homes, homesAt = type(v) == "table" and tonumber(v.value) or 0, vh.ticks() end)
local policeAt = -99999                           -- Police Supremacy checks papers itself
vh.on("police_supremacy", function() policeAt = vh.ticks() end)
vh.on("wanted_changed", function(_, v)
  if not my or not cfg.duty or type(v) ~= "table" or (tonumber(v.was) or 0) > 0 or (tonumber(v.level) or 0) < 1 or vh.ticks() - policeAt < 15000 then return end
  if my.days == papersFine or not carOf() or not drives(carOf()) then return end      -- once a day is enough
  local p, sum, t = papers(), 0, {}
  local kind = vehicleKind(carOf())
  if kind ~= "car" then                            -- on the water and in the air only its own licence is asked for
    if my.since[kind] then return end
    papersFine = my.days
    bill("Police", LICENCES[kind].missing, 300)
    return vh.notify("Police: " .. LICENCES[kind].missing .. ", $300")
  end
  if not p.licence then sum, t[#t + 1] = sum + 300, "no licence" end
  if not p.registered then sum, t[#t + 1] = sum + 100, "not registered" end
  if not p.insured then sum, t[#t + 1] = sum + 150, "not insured" end
  if sum > 0 then
    papersFine = my.days
    bill("Police", table.concat(t, ", "), sum)
    vh.notify("Police: " .. table.concat(t, ", ") .. ", $" .. sum)
  end
end)

-- ---------------------------------------------------------------------------------------------------- the clock
local function away() return n("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS") or n("CAM::IS_SCREEN_FADED_OUT") end
-- The minute of the month, and the month. A clock that stands earlier than a second ago is another save or the story: no time has passed.
local function clock()
  return n("CLOCK::GET_CLOCK_DAY_OF_MONTH") * 1440 + n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES"), (n("CLOCK::GET_CLOCK_YEAR") or 0) * 12 + (n("CLOCK::GET_CLOCK_MONTH") or 0)
end
files.card = files.card and files.card(vh, {      -- the small card beside the phone
  me = me, owe = owe, my = function() return my end, minutes = function() return minutes end, wanted = function() return cfg and cfg.card end})
local function look(now)                          -- once a second
  local ped = me()
  if not ped then return end
  load(ped)
  if n("ENTITY::IS_ENTITY_DEAD", ped) then
    seenCash, readCash = nil, nil
    local b = (my.sent or moving) and not away() and vh.has("bank") and vh.bank() or nil
    if b then                                     -- what is on its way still comes: seen now, before anything else changes the account
      if b == readBank then transferTick(now, b); if moving then freezeTick(now, b) end end
      readBank, readAt = b, now
    end
    return
  end
  local t, month = clock()
  local passed = lastClock and t - lastClock[1] or 0
  if lastClock and month ~= lastClock[2] then passed = month == lastClock[2] + 1 and passed < 0 and passed % 1440 or 0 end    -- the first of a month
  lastClock = lastClock or {}
  lastClock[1], lastClock[2] = t, month
  if passed > 0 and passed <= 1440 then
    local hours = (minutes + passed) // 60 - minutes // 60
    minutes = minutes + passed
    if hours > 0 then trade(hours); if M then M.hours(hours) end end
  end
  if away() then seenCash, readCash, notary.dark = nil, nil, now; return end      -- a load may bring another save's money
  if minutes >= 1440 then
    minutes = minutes - 1440
    vh.store.set("minutes", minutes)
    newDay()
  end
  if test then tickTest(now) end
  if M then M.tick(now) end
  if ours ~= 0 and now > oursTill then ours = 0 end
  local c, b = vh.cash(), vh.has("bank") and vh.bank() or nil
  if c and b then readAt = now end
  if not c or not b then seenCash, readCash = nil, nil
  elseif c ~= readCash or b ~= readBank then readCash, readBank = c, b      -- still moving: look again in a second
  else
    transferTick(now, b)
    freezeTick(now, b)
    if moving or my.sent then b = seenBank or b end             -- our own booking is neither income nor spending
    if seenCash and (c ~= seenCash or b ~= seenBank) then
      local dc, db = c - seenCash, b - seenBank
      local gone, last = notary.gone, notary.last          -- a booking that waited counts as in the wallet, and leaves it when it is given up: nobody bought anything (2026-12-28: $211 of tax)
      if gone and dc ~= ours and dc == gone.sum and now <= gone.till then
        dc, notary.gone = 0, nil
        if last and last.sum == -gone.sum and now - last.at < 90000 then
          if last.sum > 0 then my.inToday = math.max(0, my.inToday - last.sum) else my.outToday = math.max(0, my.outToday + last.sum) end
        end
      end
      if dc ~= 0 then notary.last = {sum = dc, at = now} end
      if dc * ours > 0 then                              -- our own bookings arrive a moment later: neither income nor spending
        local part = math.abs(dc) < math.abs(ours) and dc or ours
        ours, dc = ours - part, dc - part
      end
      seenCash, seenBank = c, b
      local change = dc + db
      local s = change > 0 and notary.came or notary.went      -- never t[a > 0] with an upvalue: Lua 5.4 may compile that wrongly
      if s.sum > 0 and change ~= 0 then
        local part = now <= s.till and math.min(s.sum, math.abs(change)) or 0
        s.sum = now <= s.till and s.sum - part or 0
        if change > 0 then
          local bank = math.min(part, math.max(db, 0))      -- what came into the wallet comes off the wallet: a fare given back looked like money out of a machine, with its fee
          change, db, dc = change - part, db - bank, dc - (part - bank)
          if M then M.skip(part) end
        else change = change + part end
      end
      if change > 0 then my.inToday = my.inToday + change elseif change < 0 then my.outToday = my.outToday - change; salesTax(-change) end
      local odd = M and M.came(change, dc, db) or db      -- what nobody can explain
      if db > 0 then paidIn(odd) end
      if dc > 0 and db < 0 and cfg.fees then extra("Bank", "Cash machine fee", MACHINE_FEE) end
    end
    seenCash, seenBank = c, b
    if M then M.L.steady(c, b, ours ~= 0 or my.sent ~= nil or moving ~= nil or fresh) end
    if not fresh then my.seen = b end                           -- fresh: still the account before the load, freezeTick compares with it
  end
  if my.auto and now >= nextCollect and ours == 0 then nextCollect = now + 8000; collect(cfg.keep, false) end
  if now >= nextSay then nextSay = now + 3000; leaseCheck(now); say() end
  if now >= nextSave then nextSave = now + 60000; vh.store.set("minutes", minutes); save() end
end
vh.on_frame(function()
  local now = vh.ticks()
  if files.card then files.card(now) end
  if test and test.spot and vh.has("draw_arrow3d") then vh.draw_arrow3d(test.spot.x, test.spot.y, test.spot.z, math.deg(test.spot.a), {size = 1.2, color = "amber"}) end
  if now < nextTick then return end
  nextTick = now + 1000
  look(now)
end)
-- A home bought or sold went through a notary: neither shopping nor income, and nobody asks where the money comes from.
vh.on("untaxed", function(_, v)
  local a = type(v) == "table" and math.tointeger(tonumber(v.amount))
  if not a or a == 0 or math.abs(a) > 2000000 then return end
  local s = a > 0 and notary.came or notary.went
  s.sum, s.till = (vh.ticks() <= s.till and s.sum or 0) + math.abs(a), vh.ticks() + 30000
end)
vh.on("ledger_new", function(_, v)                 -- given up: the wallet goes back to what it was before
  local sum = type(v) == "table" and v.pot == "cash" and v.why == "did not go through" and math.tointeger(tonumber(v.sum))
  if sum and sum ~= 0 then notary.gone = {sum = sum, till = vh.ticks() + 10000} end
end)
vh.on("bill", function(_, v)
  if type(v) ~= "table" then return end
  local ped = me()
  if ped then load(ped) end
  bill(tostring(v.from or "Somebody"):sub(1, 40), tostring(v.what or "a bill"):sub(1, 60), v.amount, v.kind, v.offence)
end)
vh.on("player_spawned", function()                 -- a load, a new body or back from the clinic: what is on its way still counts
  notary.dark = vh.ticks()
  local ped = me()
  if ped then load(ped) end                        -- another character: settled with what was seen of the old one
  test, fresh = nil, true
  seenCash, readCash, readBank, ours = nil, nil, nil, 0
  strict, sentTill = true, vh.ticks() + 15000
  if moving then moving.strict, moving.till = true, vh.ticks() + 15000 end
end)
-- Switched off: nobody keeps your money. But this also runs when the menu ends every mod after a load, to start it with the store of that
-- save: what the bank held before the load is not owed to the account of the save that was loaded. The menu says which it is. One from
-- before 2026-12-26 does not: there nothing is paid for half a minute after a black screen or a new body. It stays held and comes when
-- Economy runs again.
local function ended(why)
  if why == "load" or why == "undo" or why == "fresh" then      -- another save, with an account and a store of its own: nothing of this one is settled, said or written there
    return vh.log("economy: another save was loaded (" .. why .. ")" .. (my and my.held > 0 and ", " .. my.held .. " held in the game before it" or ""))
  end
  if my then finish() end
  local load = why == nil and vh.ticks() - (notary.dark or -1e9) < LOAD_NEAR
  if load and my and my.held > 0 then vh.log("economy: ended just after a load or a new body, " .. my.held .. " stays held")
  elseif my and my.held > 0 and vh.has("bank_add") and vh.bank_add(math.min(2000000, my.held), "Paid back by the bank") then
    vh.log("economy: switched off, " .. my.held .. " paid back")
    my.returned, my.held = math.min(2000000, my.held), math.max(0, my.held - 2000000)
    my.took = math.min(my.took, my.held)
    shift({}, my.returned)
  end
  if my and my.held > 0 and not load then vh.notify("Bank: $" .. my.held .. " could not be paid back yet. It comes when Economy is on again") end
  -- Deposits and shares are the player's own money, and this end may be a load, the end of the game or a switch: paying them out here would
  -- sell everything at each of them. They stay in the store, earn and lose nothing while the part is off (the clock counts no day it did not
  -- see), and are there when it is on again. Said once, so that nothing waits unseen.
  if my and not load and invested() >= 1 then vh.notify("Economy is off: $" .. math.floor(invested()) .. " in deposits and shares stay yours. They stand still until it is on again") end
  vh.store.set("minutes", minutes)
  save()
end
vh.on_stop(function(why) ended(why) end)

-- ---------------------------------------------------------------------------------------------------- page
local page = vh.page("Economy & money balancer")
local function dollars(v) return v and "$" .. v or "-" end
page:section("Your money")
page:status("Wallet", function() return dollars(vh.cash()) end)
page:status("Bank account", function() return vh.has("bank") and dollars(vh.bank()) or "-" end)
page:status("Open bills", function() return not my and "-" or owe() == 0 and "none" or dollars(owe()) .. (late() and ", some are late" or "") end)
page:status("Today", function() return my and "in $" .. my.inToday .. ", out $" .. my.outToday or "-" end)
page:status("Where it came from", function() return my and M and M.line() or "-" end)
page:status("Best job so far", function() return M and M.measured() or "-" end)
if makeMore then
  page:action("Money at a glance", function() vh.open_page("Money at a glance") end)
  page:help("What came from where, what it went for, what an hour of work brings, and how far the next goal is.")
  page:action("Account book", function() vh.open_page("Account book") end)
  page:help("In testing. Every booking of every mod, your money in four pots, and whether it fits after loading a save.")
end
page:status("Credit score", function()
  if not my then return "-" end
  return my.score .. (my.score >= 740 and ", excellent" or my.score >= 640 and ", good" or my.score >= 500 and ", fair" or ", bad")
end)
page:status("Next accounting", function() return "in " .. (1440 - minutes) // 60 .. " game hours" end)
page:section("Bills")
for i = 1, 4 do
  page:status(i == 1 and "Oldest" or "Bill " .. i, function()
    local b = my and my.bills[i]
    if i == 4 and my and #my.bills > 4 then return #my.bills - 3 .. " more" end
    return b and b.from .. ", " .. b.what .. ": $" .. b.left .. (b.age >= cfg.lateAfter and " (late)" or "") or "-"
  end)
end
-- Bills that wait in other parts. Where Economy does not take a part's bills (bills.lua of Injuries, Hospital, Bleeding out, Hardcore and
-- City services), a bill the game refused to book waits in that part and is tried again there. Each says how many wait and their sum:
-- event "bills_waiting" {from, count, sum}. Shown here, no more: nothing of it is owed to Economy. A part that says count 0, or nothing
-- for three minutes, is off the row.
do
  local waiting, QUIET = {}, 180000               -- from -> {count, sum, at}
  vh.on("bills_waiting", function(_, v)
    if type(v) ~= "table" or type(v.from) ~= "string" or v.from == "" then return end
    local count, sum = math.floor(tonumber(v.count) or 0), math.floor(tonumber(v.sum) or 0)
    waiting[v.from:sub(1, 40)] = count > 0 and {count = count, sum = math.max(0, sum), at = vh.ticks()} or nil
  end)
  page:status("Bills that wait in other parts", function()
    local names = {}
    for from, w in pairs(waiting) do if vh.ticks() - w.at > QUIET then waiting[from] = nil else names[#names + 1] = from end end
    table.sort(names)
    for i, from in ipairs(names) do names[i] = from .. ": " .. waiting[from].count .. ", $" .. waiting[from].sum end
    return #names == 0 and "none" or table.concat(names, " · ")
  end)
  page:help("In testing. A bill of another part that the game did not book waits there and is tried again. Here you see how many and how much, by part.")
end
local lastRow = page:action("Pay what I can now", function() if my then collect(0, true) end end)
page:help("It is also done by itself every few seconds, down to what you keep. Only the wallet is used, never the bank account.")
local LIFENAMES, LOANNAMES = {}, {}
for i, l in ipairs(LIFE) do LIFENAMES[i] = l[1] end
for i, l in ipairs(LOANS) do LOANNAMES[i] = "$" .. l end
local firstBalance = makeMore and tonumber(vh.store.get("first_balance", nil)) or 1
if makeMore and not vh.store.get("first_balance", nil) then      -- who has played with an older version stays as it was, a new player starts balanced
  firstBalance = vh.store.keys and 2 or 1
  for _, k in ipairs(vh.store.keys and vh.store.keys() or {}) do if k == "minutes" or k == "market" or k:find("^who_") then firstBalance = 1 end end
  vh.store.set("first_balance", firstBalance)
end
local LIST = {
  {id = "life", label = "Lifestyle", section = "What life costs", options = LIFENAMES, default = 3, help = "A day and rent a week: Drifter $20 and none, Modest $25 and $180, Comfortable $60 and $650, Luxury $200 and $2,400. Food and phone every day of the game; rent, electricity and water once a week. With a home of your own there is property tax instead of rent."},
  {id = "sales", label = "Sales tax", min = 0, max = 20, step = 1, default = 7, unit = "%", help = "Prices are without it, as in America. After each purchase it is taken on top, on its own."},
  {id = "tax", label = "Income tax", min = 0, max = 50, step = 5, default = 10, unit = "%", help = "On what you earned that day. Money you only take out of the bank does not count."},
  {id = "bands", label = "Income tax in bands", default = firstBalance == 2, help = "In testing. In place of the one rate: 8 % up to $5,000 of a day's income, then 12 % up to $12,000, 18 % up to $25,000, and 24 % on what is above."},
  {id = "how", label = "How your income is taxed", options = {"Once a day", "Employed", "Self-employed"}, default = 1, help = "In testing. Employed: the tax comes off each wage at once. Self-employed: you put it aside yourself and pay every seventh day."},
  {id = "compare", label = "Compare after loading", default = true, help = "In testing. The money of a loaded save against the account book. Is something missing or too much, you are asked once what it was. It never books anything."},
  {id = "wash", label = "The laundrette takes money", default = true, help = "In testing. Unexplained cash comes back into the account a day later, less a fifth. Sometimes the police are quicker."},
  {id = "audits", label = "The tax office asks questions", default = true, help = "In testing. Who rounds up a tax return may be asked for three receipts, on the phone or at a counter. Off: only a letter and the bill."},
  {id = "interest", label = "Interest on late bills, a day", min = 0, max = 10, step = 1, default = 2, unit = "%"},
  {id = "lateAfter", label = "A bill is late after", min = 2, max = 7, step = 1, default = 2, unit = "days"},
  {id = "lateFee", label = "Fee for a late bill", min = 0, max = 100, step = 5, default = 15, unit = "$"},
  {id = "balance", label = "Money balance", section = "Balance", options = {"As before", "Balanced", "Strict"}, default = firstBalance, help = "Balanced: an hour of ordinary work brings $4,000 at first and up to $11,000 in the highest rank, and each day of the game costs what a month does. Strict: a third less, and dearer. Races pay as ever."},
  {id = "level", label = "Price level", min = 25, max = 400, step = 25, default = 100, unit = "%", help = "Living costs and insurance."},
  {id = "grow", label = "Dearer the richer I am", default = true, help = "Only with the balance as before. With $10,000 half as much again, with $100,000 twice, at most three times: money keeps its worth."},
  {id = "keep", label = "Leave this in my wallet", min = 0, max = 1000, step = 50, default = 50, unit = "$", help = "While bills are open, everything above it is collected."},
  {id = "tell", label = "Tell me about it", default = true},
  {id = "card", label = "Money card while the phone is out", default = true, help = "Wallet, bank, open bills and the next accounting on a small card at the edge of the screen, as long as you hold the phone."},
  {id = "news", label = "Shares follow the news", default = true, help = "What the city talks about moves the prices a little."},
  {id = "trades", label = "A bonus for several trades in a day", default = true, help = "In testing. 5 % of the day's wages for each trade after the first one, up to three, $1,000 at most. Not with the balance as before."},
  {id = "week", label = "A letter about my week", default = true, help = "In testing. Every seventh day: what came in, what went out, your best job."},
  {id = "duty", label = "Licence and papers are required", section = "Your car", default = true, help = "Driving licence, registration and insurance. Caught without: a fine."},
  {id = "rules", label = "Driving test with rules", default = true, help = "Speed limit, red lights, pavement and the wrong side count as mistakes, three are too many, and at the end you park. Off: two minutes without a crash."},
  {id = "seize", label = "A freeze takes your bank balance", default = true, help = "While the bank investigates, the money in the game's own account is taken out and paid back afterwards. Your saves are copied first."},
  {id = "fees", label = "Bank fees", section = "Bank and insurance", default = true, help = "$3 at a cash machine, $12 a week for the account (free from $1,500 in the bank)."},
  {id = "watch", label = "Bank looks at deposits", options = {"Never", "Normal", "Strict"}, default = 2, help = "From $10,000 at once, or several just below it, a deposit is reported. Too much of it: investments and loans are frozen for three days."},
  {id = "collector", label = "A debt collector comes in person", default = true, help = "When a bill is four days old, on foot and at most once a day. You can pay, take instalments, or walk away."},
  {id = "force", label = "Debts are collected in steps", default = true, help = "In testing. For bills that stay late: a letter, a third of each wage, the savings, at last a car. Never your home, and it stops when nothing is late."},
  {id = "loan", label = "Loan", options = LOANNAMES, default = 2},
}
cfg = page:settings(LIST)
-- Hardcore's rule book, event "rules" {step = 1 to 4, parts}: one step for all strict parts. It sets the rows as you would, so each can
-- be changed here afterwards. The money balance is not in it: that stays the player's own choice.
local rowOf = {}                                 -- setting -> its row: the settings follow each other, each heading is a row of its own
for _, e in ipairs(LIST) do if lastRow then lastRow = lastRow + (e.section and 2 or 1); rowOf[e.id] = lastRow end end
local RULES = {{level = 100, watch = 1, life = "Drifter"}, {level = 100, watch = 2, life = "Modest"}, {level = 125, watch = 2, life = "Modest"}, {level = 150, watch = 3, life = "Modest"}}
vh.on("rules", function(_, v)
  local step = type(v) == "table" and math.tointeger(v.step)
  local rule = step and RULES[step]
  if not rule or type(v.parts) == "table" and v.parts.economy == false then return end
  local set = {level = rule.level, watch = rule.watch}
  for i, name in ipairs(LIFENAMES) do if name == rule.life then set.life = i end end
  for id, value in pairs(set) do
    cfg[id] = value
    vh.store.set("cfg." .. id, value)
    if rowOf[id] then page:set(rowOf[id], value) end
  end
  vh.log(string.format("economy: rule book, step %d: prices %d %%, deposits %s, life %s", step, cfg.level, ({"never", "normal", "strict"})[cfg.watch], rule.life))
end)
page:action("Take the loan", function() borrow() end)
page:help("Ten days, 1 to 3.5 % interest a day by your credit score. One at a time.")
page:status("Your loan", function() return my and my.loan and "$" .. my.loan.left .. " left, " .. my.loan.days .. " days" or "none" end)
page:action("Pay the loan back now", repay)
page:status("Health insurance", function() return my and my.insured and "yes" or "no" end)
page:action("Take out or cancel health insurance", function()
  if not my then return end
  insure(false, not my.insured)
  vh.notify("Economy: health insurance " .. (my.insured and "on, $" .. (monthly() and healthPrice() or PREMIUM) .. " a day, pays 80 % of medical bills" or "cancelled"))
end)
page:action("Declare bankruptcy", bankrupt)
page:help("From $2,000 of debt: it is all gone, with the cash in your wallet and your investments. Your score drops to 300, no loan for ten days.")
page:section("Car and licence")
page:status("Licence", function() return my and (my.suspended > 0 and "suspended" or my.licence and "yes" or "none") or "-" end)
page:action("Open the car office", function() vh.open_page("Car and licence") end)
page:help("Driving test, registration and car insurance.")
page:section("Bank")
page:status("Held by the bank", function() return my and (my.held > 0 and "$" .. my.held .. (my.frozen > 0 and ", " .. my.frozen .. " days" or ", on its way back") or my.frozen > 0 and "frozen, " .. my.frozen .. " days" or "nothing") or "-" end)
page:action("End the investigation now", release)
page:help("Pays the held money back at once, if something went wrong.")
page:action("Pay the last held money back again", function()
  if not my then return end
  local b = vh.has("bank") and vh.bank()
  if my.returned < 1 or my.held > 0 or not b or b >= my.returned then return vh.notify("Bank: nothing is missing") end
  my.held, my.returned, my.again = my.returned, 0, true
  my.took = my.held
  save()
  vh.notify("Bank: $" .. my.held .. " comes back in a moment")
end)
page:help("Only after you loaded a save from the time of the freeze: there the account is still empty. It works once.")
page:action("Test: freeze the account", function()
  if my and my.frozen == 0 then my.frozen, nextMove = FROZEN_DAYS, 0; if M then M.frozen(0) end; save(); vh.notify("Bank: frozen for " .. FROZEN_DAYS .. " days") end
end)
page:section("Investments")
page:status("Invested", function() return my and "$" .. string.format("%d", invested() // 1) .. (my.frozen > 0 and ", frozen for " .. my.frozen .. " days" or "") or "-" end)
page:action("Open the investments", function() vh.open_page("Investments") end)
page:section("Last bookings")
for i = 1, 5 do page:status(i == 1 and "Latest" or "Before " .. i - 1, function() return my and my.book[i] or "-" end) end
page:section("Try it")
page:action("Test: a bill of $25", function() if my then bill("Test", "a bill", 25) end end)
page:action("Test: a day passes", function() if my then newDay() end end)

local function testLeft()                        -- the seconds that are left and the way driven
  local yards = vh.has("units") and vh.units() == "imperial"
  return string.format(yards and "%d s, %d yd" or "%d s, %d m", math.max(0, (test.till - vh.ticks()) // 1000), test.way * (yards and 1.0936 or 1) // 1)
end
do                                                -- blocks: Lua allows 200 names in one file
local carPage = vh.page("Car and licence")
carPage:section("Licence and car")
carPage:status("Driving licence", function()
  if not my then return "-" end
  if test then return "test: " .. testLeft() end
  return my.suspended > 0 and "suspended, " .. my.suspended .. " days" or my.licence and "yes, " .. my.points .. " points" or "none"
end)
carPage:status("This car", function()
  local v = my and carOf()
  if not v then return "you are on foot" end
  return my.cars[carKey(v)] and "registered" .. (my.carInsured and ", insured" or ", not insured") or "not registered"
end)
carPage:status("Registered cars", function() return my and carCount() or "-" end)
carPage:action("Take the driving test ($48)", function() startTest("car") end)
carPage:help("Two minutes and 800 m without a crash, under 70 mph and without the police. At twelve points the licence is gone for a week.")
carPage:action("Register this car ($85)", register)
carPage:help("Road tax is $12 a week for each car. A car is known by its model.")
carPage:action("Take this car off the register", unregister)
carPage:action("Car insurance: take out or cancel", function()
  if not my then return end
  if not my.carInsured and M and M.W and M.W.why() then return insure(true, true) end
  insure(true, not my.carInsured)
  vh.notify("Economy: car insurance " .. (my.carInsured and "on, $40 a week for each car, more with points" or "cancelled"))
end)

carPage:action("Report a damage to the car insurance", function() if my and M then M.report() end end)
carPage:help("Sit in the damaged car. An expert comes, looks at it and pays into your account. After that the premium is a quarter higher.")

end
do
local bankPage = vh.page("Investments")
bankPage:section("What you have")
for _, f in ipairs(FUNDS) do bankPage:status(f.name, function() return my and string.format("$%d", my.put[f.id] // 1) or "-" end) end
bankPage:status("Account", function()
  if not my then return "-" end
  return my.frozen > 0 and "under investigation, " .. my.frozen .. " days" or my.suspicion >= 50 and "being watched" or "in order"
end)
bankPage:section("Pay in or out")
cfg.fund, cfg.amount = 1, 3
local fundNames, amountNames = {}, {}
for i, f in ipairs(FUNDS) do fundNames[i] = f.name end
for i, a in ipairs(AMOUNTS) do amountNames[i] = "$" .. a end
bankPage:choice("Where", fundNames, 1, function(i) cfg.fund = i end)
for _, f in ipairs(FUNDS) do bankPage:info(f.name .. ": " .. f.info) end
bankPage:choice("How much", amountNames, 3, function(i) cfg.amount = i end)
bankPage:action("Pay in from my wallet", invest)
bankPage:action("Pay out to my wallet", cashOut)
bankPage:help("There is no limit to what you can have here. Out: $5,000 at a time, as much as the wallet takes. It is the mod's own account, not the one in the game's phone.")
if makeMore then bankPage:info("Interest is for days you played: 40 minutes make a whole one. Sleeping through a week brings none.") end
end

-- ---------------------------------------------------------------------------------------------------- apps on the phone
-- The menu's apps on the game's phone (vh.phone_app, 2026-12-22): the same money as above, to look at and to act on. What costs
-- something asks first. Money out of the game's account is a transfer: it takes a moment and only counts once it has arrived.
local function money(v)
  local s = string.format("%d", math.floor(math.abs(v or 0) + 0.5))
  s = s:reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^,", "")
  return ((v or 0) < -0.5 and "-$" or "$") .. s
end
local function account() return vh.has("bank") and vh.bank() or nil end
local function percent(v) return string.format("%s%.1f %%", v < 0 and "-" or "+", math.abs(v) * 100) end
local function fromAccount(amount, what)          -- why not, or nil when it is on its way
  if my.frozen > 0 then return "The account is frozen" end
  local b = account()
  if not b or b < amount + 1 then return "Not enough in the account" end
  return transferStart(true, amount, what)
end
local function settle(b, sum)                    -- this bill, not the oldest
  for i, x in ipairs(my.bills) do
    if x == b then
      b.left, b.paid = b.left - sum, (b.paid or 0) + sum
      paidFor(b, sum)
      if b.left <= 0 then
        if b.age < cfg.lateAfter then rate(2, "bills paid in time") end
        settled(b)
        table.remove(my.bills, i)
      end
      book(b.from .. ": $" .. sum .. " paid" .. (b.left > 0 and ", $" .. b.left .. " open" or ""))
      save()
      return say()
    end
  end
end
local function billOf(id) for _, b in ipairs(my.bills) do if b.id == id then return b end end end
local function payWallet(b)
  if paying() then return vh.notify("Economy: a transfer for your bills is on its way") end
  if billOf(b.id) ~= b then return vh.notify("Bank: this bill is paid") end      -- or it is another character's
  local part = math.floor(math.min(b.left, vh.cash() or 0, 20000))
  if part < 1 then return vh.notify("Bank: there is no cash in your wallet") end
  local ok, why = vh.cash_take(part, b.from)
  if not ok then return vh.notify("Bank: not paid - " .. tostring(why)) end
  mine(-part)
  settle(b, part)
  vh.notify("Bank: $" .. part .. " paid to " .. b.from)
end
function ARRIVED.bills(w, got)
  local to = w.to or "all open bills"
  if got < 1 then return vh.notify("Bank: the transfer to " .. to .. " did not go through") end
  local rest = got
  for _, x in ipairs(type(w.list) == "table" and w.list or {}) do
    local b = billOf(x[1])
    local part = b and math.min(rest, x[2], b.left) or 0
    if part > 0 then settle(b, part); rest = rest - part end
  end
  if rest > 0 then my.held = my.held + rest end     -- nothing left to pay with it: it goes back to the account
  vh.notify("Bank: $" .. (got - rest) .. " transferred to " .. to)
end
local function payBills(list, sum, to)            -- LIST as the page showed it: {id, sum} each
  for _, x in ipairs(list) do
    local b = billOf(x[1])
    if not b or b.left ~= x[2] then return vh.notify("Bank: your bills have changed, look again") end
  end
  local why = fromAccount(sum, {kind = "bills", list = list, to = to})
  vh.notify(why and "Bank: " .. why or "Bank: $" .. sum .. " is on its way" .. (to and " to " .. to or ""))
end
local function allBills()
  local list, sum = {}, 0
  for i, b in ipairs(my.bills) do list[i] = {b.id, b.left}; sum = sum + b.left end
  return list, sum
end
local WAIT = {kind = "text", text = "One moment, the bank is reading your account."}
local function step(text, names, at, set, sub)     -- a value with left and right
  return {kind = "step", text = text, sub = sub, right = names[at], on = function(dir) set((at - 1 + dir) % #names + 1) end}
end
local function add(p, ...) for _, i in ipairs({...}) do p[#p + 1] = i end return p end
local function scoreWord() return my.score >= 740 and "excellent" or my.score >= 640 and "good" or my.score >= 500 and "fair" or "bad" end
local function frozenRow(p)
  if my.frozen > 0 then add(p, {kind = "text", tone = "warn", text = "Your account is frozen for " .. my.frozen .. " more days: the bank looks into your deposits. " .. (my.held > 0 and money(my.held) .. " is held and comes back." or "")}) end
end
-- The counter of an insurance office (Shops and counters, "counter_ask"): the same contracts as in the bank on your phone.
local function insuranceRows(p)
  local price = monthly() and healthPrice() or PREMIUM
  add(p, {text = "Health insurance", sub = "$" .. price .. " a day, pays 80 % of medical bills", right = my.insured and "on" or "off", tone = my.insured and "good" or "quiet",
          confirm = my.insured and "Cancel the health insurance?" or "Take out health insurance for $" .. price .. " a day?", on = function() insure(false, not my.insured) end},
         {text = "Car insurance", sub = "$40 a week for each car, more with points", right = my.carInsured and "on" or "off", tone = my.carInsured and "good" or "quiet", why = not my.carInsured and M and M.W and M.W.why() or nil,
          confirm = my.carInsured and "Cancel the car insurance?" or "Take out car insurance for all your registered cars?", on = function() insure(true, not my.carInsured) end})
  if M then M.C.coverRows(p) end
  if M and my.carInsured then
    add(p, {kind = "button", text = "Report a damage", why = M.claimWhy(), confirm = "Send for the expert? They look at the car you sit in.", on = M.report})
    if M.W and M.W.now() > M.W.ASK then add(p, {kind = "text", tone = "warn", text = "You have reported a lot lately. The next expert will ask questions."}) end
    if M.careful() then add(p, {kind = "text", tone = "good", text = "You drive carefully: 15 % off your car insurance."}) end
    if my.claims > 0 then add(p, {kind = "text", tone = "quiet", text = "Your premium is " .. my.claims * 25 .. " % higher after what you reported. It goes down again week by week." .. (M.monthly() and " Each claim still on record takes a fifth off the next one." or "")}) end
  end
end
vh.on("counter_ask", function(_, v)
  if type(v) ~= "table" or v.kind ~= "insurance" or not my then return end
  local rows, items = {}, {}
  insuranceRows(rows)
  for i, r in ipairs(rows) do items[i] = {kind = r.kind, text = r.text, sub = r.sub, right = r.right, tone = r.tone, why = r.why, confirm = r.confirm, act = r.on and "row:" .. r.text or nil, leave = r.kind == "button" or nil} end
  vh.emit("counter", {from = "economy", kind = "insurance", name = "Insurance", items = items})
end)
vh.on("counter_do", function(_, v)
  if type(v) ~= "table" or v.from ~= "economy" or not my then return end
  local rows = {}
  insuranceRows(rows)
  for _, r in ipairs(rows) do
    if r.on and v.act == "row:" .. r.text and not r.why then
      r.on()
      return r.kind ~= "button" and vh.emit("counter_said", {from = "economy", text = r.right == "on" and "Cancelled. I hope you know what you are doing." or "Signed. You are covered from today.", ok = true}) or nil
    end
  end
end)

if makeMore then
  local S = stage(vh, "economy")
  TAXES.day = S.day
  receipts = receipts(vh, "economy", S, {
    fund = {undo = function(d) if not my then return false end my.put[d.id] = math.max(0, (my.put[d.id] or 0) - d.sum); save() end},
    term = {has = function(d) for _, t in ipairs(my and my.terms or {}) do if t.no == d.no then return true end end return false end, undo = function(d)
      for i, t in ipairs(my.terms) do if t.no == d.no then table.remove(my.terms, i); my.signed["term" .. t.no] = nil; return save() end end
    end},
    share = {undo = function(d)
      if not my then return false end
      local h = my.stock[d.id] or {count = 0, paid = 0}
      h.count, h.paid = h.count - d.count, math.max(0, h.paid - d.paid)
      my.stock[d.id] = h.count > 1e-6 and h or nil
      save()
    end},
  })
  M = makeMore(vh, S, {who = function() return who end, whose = function() return whose end, rate = rate, extra = extra, contract = contract, registerKey = registerKey, REGISTER = REGISTER, invested = invested, settled = settled, fromAccount = fromAccount, rateNow = rateNow, n = n, money = money, cfg = cfg, my = function() return my end, LIFE = LIFE, PREMIUM = PREMIUM, ARRIVED = ARRIVED, market = function() return market end,
    book = book, release = release, mail = mail, mine = mine, bill = bill, payOff = payOff, owe = owe, save = save, say = say, transfer = transferStart, level = level, ownHome = ownHome, carCount = carCount,
    carOf = carOf, carKey = carKey, drives = drives, busy = function() return paying() or ours ~= 0 end,
    whyAccount = function(sum) local b = account() return my.frozen > 0 and "The account is frozen" or (not b or b < sum + 1) and "Not enough in the account" or nil end,
    allFromAccount = function() local list, sum = allBills() return fromAccount(sum, {kind = "bills", list = list}) end,
    distance = function(m) return vh.has("units") and vh.units() == "imperial" and string.format("%.1f miles", m / 1609) or string.format("%.1f km", m / 1000) end})
end
if M and M.G then M.G.menu(vh.page("Money at a glance")) end
if M then M.L.menu(vh.page("Account book")) end
local loanAt                                      -- the loan chosen on the phone; before that as on the page
local function bankView(path)
  if not my then return {title = "Bank", WAIT} end
  local index = tonumber(path:match("^bill:(%d+)"))
  if index then
    local b = billOf(index)
    if not b then return {title = "Bills", {kind = "text", text = "This bill is paid."}} end
    local cash, have, sum, way = vh.cash() or 0, account() or 0, b.left, paying() and "A transfer for your bills is on its way" or nil
    return {title = b.from,
      {kind = "head", text = b.what, right = money(b.left), tone = b.age >= cfg.lateAfter and "bad" or nil, sub = b.age >= cfg.lateAfter and "late: it grows every day" or b.age == 0 and "from today" or "from yesterday, late tomorrow"},
      {kind = "button", text = "Pay from the account", why = way or my.frozen > 0 and "The account is frozen" or have <= sum and "Not enough in the account" or nil,
       confirm = "Pay " .. money(sum) .. " from your account?", on = function() payBills({{index, sum}}, sum, b.from) end},
      {kind = "button", text = cash > 0 and cash < b.left and "Pay a part in cash: " .. money(cash) or "Pay from the wallet", why = way or cash < 1 and "No cash in your wallet" or nil,
       confirm = "Pay " .. money(math.min(sum, cash, 20000)) .. " in cash?", on = function() payWallet(b) end}}
  end
  if path == "bills" then
    local p = {title = "Bills", {kind = "head", text = "To pay", right = money(owe()), tone = late() and "bad" or owe() > 0 and "warn" or "good"}}
    for i, b in ipairs(my.bills) do
      add(p, {text = b.from, sub = b.what .. (b.age >= cfg.lateAfter and ", late" or ""), right = money(b.left), tone = b.age >= cfg.lateAfter and "bad" or nil, open = "bill:" .. b.id})
    end
    if #my.bills == 0 then add(p, {kind = "text", text = "Nothing is open."})
    else
      local list, sum = allBills()
      add(p, {kind = "button", text = "Pay all from the account", confirm = "Pay all open bills, " .. money(sum) .. ", from your account?",
              why = paying() and "A transfer for your bills is on its way" or (account() or 0) <= sum and "Not enough in the account" or nil, on = function() payBills(list, sum) end})
    end
    return add(p, {text = "Pay by themselves", sub = "From the wallet, down to " .. money(cfg.keep), right = my.auto and "on" or "off", tone = my.auto and "good" or "quiet",
                   on = function() my.auto = not my.auto; save() end})
  end
  if path == "loan" then
    local most, l = limit(), my.loan
    local p = {title = "Loan and credit", {kind = "bar", text = "Credit score " .. my.score, right = scoreWord(), value = (my.score - 300) / 550, tone = my.score >= 640 and "good" or my.score >= 500 and "warn" or "bad"},
               {kind = "text", text = "Paying in time lifts it, a late bill costs fifteen points. It decides what you can borrow and at what rate."}}
    if l then
      add(p, {kind = "head", text = "Your loan", right = money(l.left), sub = l.days .. " days, " .. string.format("%.1f %% a day", l.rate * 100)},
             {kind = "button", text = "Pay it back from the wallet", confirm = "Pay back " .. money(l.left) .. " now?", why = (vh.cash() or 0) < l.left and "Not enough cash in your wallet" or nil, on = repay})
    else
      local at = loanAt or cfg.loan
      local want = LOANS[at]
      add(p, step("How much", LOANNAMES, at, function(i) loanAt = i end, "Up to " .. money(most)),
             {kind = "button", text = "Take the loan", why = my.frozen > 0 and "Not while the account is frozen" or M and M.warrant() and "Not while the police are looking for you" or my.broke > 0 and "Not for " .. my.broke .. " days after a bankruptcy" or late() and "Not with late bills" or want > most and "Your score does not allow that much" or nil,
              confirm = string.format("Borrow %s for %d days at %.1f %% a day? The first instalment comes tomorrow.", money(want), LOAN_DAYS, rateNow() * 100), on = function() borrow(at) end})
    end
    if M then
      M.C.loanRows(p)
      add(p, {kind = "section", text = "More"}, {text = "Why this score", open = "score"}, {text = "Debts and instalments", right = M.C.debts() > 0 and money(M.C.debts()) or "none", tone = my.force > 0 and "bad" or "quiet", open = "debts"})
    end
    local all = M and M.C.debts() or owe() + (l and l.left or 0)
    return add(p, {kind = "section", text = "The last way out"},
      {kind = "button", danger = true, text = "Declare bankruptcy", why = all < 2000 and "Only from $2,000 of debt" or nil, on = bankrupt,
       confirm = "All debts are gone, and so are your cash, your investments and your good name. No loan for ten days. Really?"})
  end
  if path == "book" then
    local p = {title = "Bookings"}
    for i, t in ipairs(my.book) do
      local at = my.bookAt[i] or 0
      local days = at > 0 and minuteNow() // 1440 - at // 1440
      add(p, {kind = "text", text = (days and days >= 0 and string.format("%s %02d:%02d  ", days == 0 and "Today" or days == 1 and "Yesterday" or days .. " days ago", at % 1440 // 60, at % 60) or "") .. t})
    end
    return #p > 0 and p or {title = "Bookings", {kind = "text", text = "Nothing yet."}}
  end
  if path == "insurance" then local p = {title = "Insurance"}; insuranceRows(p); return p end
  local book = M and M.L.page(path)
  if book then return book end
  if M and path == "house" then return M.housePage() end
  if M and M.G and path == "glance" then return M.G.page() end
  if M and path == "frozen" then return M.frozenPage() end
  if M and path == "score" then return M.C.scorePage() end
  if M and path == "debts" then return M.C.debtsPage() end
  if M and path == "plan" then return M.C.planPage() end
  if M and path:find("^purpose:") then local p = M.C.purposePage(path:sub(9)); if p then return p end end
  local p = {title = "Bank", {kind = "head", text = "Account", right = account() and money(account() + my.held) or "-", sub = "Wallet " .. money(vh.cash())}}
  frozenRow(p)
  if M and my.frozen > 0 then add(p, {text = "What you can do about it", tone = "warn", open = "frozen"}) end
  add(p,
    {text = "Bills", right = owe() > 0 and money(owe()) or "none", tone = late() and "bad" or owe() > 0 and "warn" or "quiet", open = "bills"},
    {text = "Loan and credit", right = my.loan and money(my.loan.left) or tostring(my.score), open = "loan"},
    {text = "Insurance", right = my.insured and my.carInsured and "health, car" or my.insured and "health" or my.carInsured and "car" or "none", open = "insurance"},
    M and M.L.on and {text = "Account book", sub = my.gap and "Does not fit after loading" or "Every booking, in four pots", tone = my.gap and "warn" or nil, open = "ledger"} or {text = "Bookings", open = "book"})
  if M and M.G then add(p, {text = "Money at a glance", sub = "Where it came from, what it was for, the next goal", open = "glance"}) end
  if M then add(p, {text = "Household", sub = "What a day costs, where the money comes from, a goal", open = "house"}) end
  return add(p,
    {kind = "section", text = "Today"},
    {text = "Came in", right = money(my.inToday), tone = my.inToday > 0 and "good" or "quiet"},
    {text = "Went out", right = money(my.outToday), tone = "quiet"},
    {text = "Next accounting", right = "in " .. (1440 - minutes) // 60 .. " hours", tone = "quiet"})
end

local function taxView(path)
  if not my then return {title = "Taxes", WAIT} end
  if M and path == "return" then return M.returnPage() end
  if M and path == "audit" then return M.X.auditPage() end
  local income = M and M.taxable() or my.inToday
  local open = {}
  for i, b in ipairs(my.bills) do if TAXES[b.from] then open[#open + 1] = {i, b} end end
  local p = {title = "Taxes", {kind = "head", text = "Income tax so far today", right = money(M and M.X.tax(income) or income * cfg.tax / 100), sub = "Due in " .. (1440 - minutes) // 60 .. " hours"},
    {text = "Income today", right = money(income), tone = "quiet"}, {text = "Income tax", right = (M and M.X.rate(income) or cfg.tax) .. " %", tone = "quiet"},
    {text = "Sales tax", sub = "On top of every purchase", right = TAXES.rate() .. " %", tone = "quiet"},
    {text = "Road tax", sub = "A week, for each registered car", right = money(ROAD_TAX * carCount()), tone = "quiet"},
    {kind = "section", text = "To pay"}}
  if M then
    local at = #p
    M.X.rows(function(row) table.insert(p, at, row); at = at + 1 end)
    table.insert(p, at, step("How your income is taxed", {"Once a day", "Employed", "Self-employed"}, cfg.how, function(i) cfg.how = i; vh.store.set("cfg.how", i); if rowOf.how then page:set(rowOf.how, i) end say() end, "Off each wage, or put aside"))
  end
  if M and my.ret then table.insert(p, 2, {text = "Tax return", sub = "What your car and your goods cost you comes off", right = "open", tone = "warn", open = "return"}) end
  for _, x in ipairs(open) do
    local b = x[2]
    add(p, {text = b.from, sub = b.what .. (b.age >= cfg.lateAfter and ", late" or ""), right = money(b.left), tone = b.age >= cfg.lateAfter and "bad" or "warn", why = paying() and "A transfer for your bills is on its way" or nil,
            confirm = "Pay " .. money(b.left) .. " from your account?", on = (function(sum) return function() payBills({{b.id, sum}}, sum, b.from) end end)(b.left)})
  end
  if #open == 0 then add(p, {kind = "text", text = "Nothing is due."}) end
  if #my.taxed > 1 then
    local points, sum = {}, 0
    for i, t in ipairs(my.taxed) do points[i] = t; sum = sum + t end
    add(p, {kind = "chart", text = "The last " .. #points .. " days", right = money(sum), points = points, tone = "warn"})
  end
  return p
end

local HOLDER                                      -- whose papers these are
local function holder()
  local name = tostring((vh.model_name(vh.model_key(me()) or 0)) or ""):lower()
  return name:find("lucia") and "Lucia" or name:find("jason") and "Jason" or "You"
end
local function licenceCard(k)
  local l = LICENCES[k]
  local day = k == "car" and (my.licence and (my.since.car or 0)) or k ~= "car" and my.since[k]
  local bad = k == "car" and my.suspended > 0
  local soon = k == "gun" and my.gunDays > 0
  local off, why = 0, nil                         -- the gun permit: days it is withdrawn, and the reason
  if k == "gun" and P then
    local p = keeper() or permit()                -- the wallet's, while that keeps it
    day, soon = (p.have or p.fake) and (my.since.gun or my.days) or nil, p.check > 0
    if p.have and not p.fake then off, why = p.hold, p.why end
  end
  local fields = {{"Number", day and string.format("L%s-%s%d", who:sub(-3), l.letter, 1000 + day * 7 % 9000) or "-"}, {"Since", day and "day " .. day or "-"}, {"Allows", l.allows}}
  if k == "car" then fields[4] = {"Points", my.points .. " of " .. POINTS_OUT} end
  if off > 0 then
    fields[4], fields[5] = {"Valid again", off == 1 and "in 1 day" or "in " .. off .. " days"}, {"Reason", tostring(why or "-"):sub(1, 40)}
    return {kind = "card", paper = true, text = l.name, sub = HOLDER, right = off == 1 and "suspended, 1 day" or "suspended, " .. off .. " days", tone = "bad", fields = fields}, day, soon
  end
  return {kind = "card", paper = true, text = l.name, sub = HOLDER, right = bad and "suspended, " .. my.suspended .. " days" or day and "valid" or soon and "being checked" or "none",
          tone = bad and "bad" or day and "good" or soon and "warn" or "quiet", fields = fields}, day, soon
end
local function openWallet()
  if P and P.runs(vh.ticks()) and vh.has("phone_open") and vh.phone_open("phone.web", "site:gun-law|permits") then return end
  if not (vh.has("phone_open") and vh.phone_open("licence.wallet", "class:gun")) then vh.notify("Motor vehicle office: the wallet is an app on your phone") end
end
local function licencePage(k)
  local l = LICENCES[k]
  local c, day, soon = licenceCard(k)
  local p = {title = l.name, c, {kind = "text", text = l.about}}
  if test then
    return add(p, {kind = "bar", text = "Test running", right = testLeft(), value = clamp(test.way / LICENCES[test.kind].way, 0, 1)})
  end
  local fake = day and my.fake[k]
  if fake then add(p, {kind = "text", tone = "quiet", text = "forged"}) end
  if k == "gun" and P and P.runs(vh.ticks()) then return add(p, {kind = "text", text = "Gun permits has a page of its own. You apply for it there."}, {text = "Open the page", on = openWallet}) end
  if k == "gun" and keeper() then return add(p, {kind = "text", text = "Your wallet keeps this permit. You apply for it there."}, {text = "Open the wallet", on = openWallet}) end
  if soon and P then
    local r = past()
    local waits = r and (r.warrant and "The police are looking for you" or P.past(r))
    if waits then add(p, {kind = "text", tone = "warn", text = "The check waits as long as something speaks against you: " .. waits .. ". The fee is not lost."}) end
  end
  if soon or day and not fake then return p end
  local v = carOf()
  local why = k == "car" and my.suspended > 0 and "Suspended for " .. my.suspended .. " more days" or nil
  if k == "gun" then
    why = gunWhy()
    return add(p, {kind = "button", text = "Apply for it", why = why, confirm = "Apply for the permit? The fee is " .. money(l.fee) .. ", the check of your past takes until tomorrow.", on = applyGun})
  end
  why = why or not v and (k == "car" and "Sit in a car first" or k == "boat" and "Sit in a boat first" or "Sit in an aircraft first") or k == "boat" and vehicleKind(v) ~= "boat" and "This is no boat" or nil
  return add(p, {kind = "button", text = "Take the test", why = why, confirm = "Start the test now? The fee is " .. money(l.fee) .. ".", on = function() startTest(k) end})
end
local function walletView(path)
  if not my then return {title = "Licences", WAIT} end
  HOLDER = holder()
  local school = M and M.school()                 -- the part Licence keeps them now
  local k = path:match("^licence:(%a+)$")
  if k and LICENCES[k] and not school then return licencePage(k) end
  if path == "cars" then
    local v = carOf()
    local key = v and carKey(v)
    local p = {title = "Vehicle papers"}
    for _, name in pairs(my.cars) do
      add(p, {kind = "card", paper = true, text = "Registration", sub = name, right = my.carInsured and "insured" or "not insured", tone = my.carInsured and "good" or "warn", fields = {{"Owner", HOLDER}, {"Road tax", "$" .. ROAD_TAX .. " a week"}}})
    end
    if #p == 0 then add(p, {kind = "text", text = "No car is registered in your name."}) end
    if key and not my.cars[key] then add(p, {kind = "button", text = "Register this car", confirm = "Register the car you sit in for " .. money(REGISTER) .. "?", on = register})
    elseif key then add(p, {text = "Take this car off the register", confirm = "Take it off? Then it has no papers any more.", danger = true, on = unregister})
    else add(p, {kind = "text", text = "Sit in a car to register it."}) end
    if M then M.C.carRows(p) end
    insuranceRows(p)
    return p
  end
  local p = {title = "Licences"}
  if school then add(p, {kind = "text", text = "Your licences are in your wallet now, the driving school looks after them. Your cars are still here."}) end
  if school and keeper() then
    local c = licenceCard("gun")
    add(p, c.right == "none" and {text = "Gun permit", right = c.right, tone = c.tone, on = openWallet} or c)
    if c.right ~= "none" then add(p, {text = "Open the wallet", tone = "quiet", on = openWallet}) end
  end
  for _, id in ipairs(school and {} or {"car", "gun", "boat", "pilot"}) do
    local c, day = licenceCard(id)
    if day then add(p, c) else add(p, {text = id == "car" and "Get your driving licence" or LICENCES[id].name, right = c.right, tone = c.tone, open = "licence:" .. id}) end
    if day and my.fake[id] then add(p, {text = "About this paper", tone = "quiet", open = "licence:" .. id}) end      -- the card itself says nothing
  end
  local v = carOf()
  local s = v and papers()
  add(p, {text = "Vehicle papers", right = carCount() == 1 and "1 car" or carCount() .. " cars", open = "cars"})
  if s then
    local car = s.kind == "car"                   -- on the water and in the air only its own licence is asked for
    local miss = (not s.allowed and "licence, " or "") .. (car and not s.registered and "registration, " or "") .. (car and not s.insured and "insurance, " or "")
    add(p, {text = "If the police stop you now", sub = miss == "" and "Everything is in order" or "Missing: " .. miss:sub(1, -3), right = miss == "" and "fine" or "trouble", tone = miss == "" and "good" or "bad"})
  end
  return p
end

if vh.has("phone_app") then
  vh.phone_app{id = "bank", name = "Bank", icon = "bank", colour = 0x2F6F8F, view = bankView}
  if files.invest then
    vh.phone_app{id = "invest", name = "Invest", icon = "chart", colour = 0x3E7F5B, view = files.invest(vh, {
      my = function() return my end, market = function() return market end, more = function() return M end, receipts = function() return receipts end,
      ARRIVED = ARRIVED, AMOUNTS = AMOUNTS, FUNDS = FUNDS, TERMS = TERMS, STOCKS = STOCKS, WAIT = WAIT, money = money, percent = percent, account = account,
      fromAccount = fromAccount, transfer = transferStart, invested = invested, mine = mine, paidIn = paidIn, owe = owe, save = save, book = book,
      contract = contract, add = add, step = step, frozenRow = frozenRow})}
  end
  vh.phone_app{id = "taxes", name = "Taxes", icon = "tax", colour = 0x8A6A2F, view = taxView}
  vh.phone_app{id = "papers", name = "Licences", icon = "card", colour = 0x5A5F9E, view = walletView}
end
-- Documents on the phone (Phone apps): what is agreed on, written down. Every figure is the one the code above works with.
do
  local function paper(id, group, name, sub, right, tone, fields, clauses, app, path)
    local day = my.signed[id]
    if day then fields[#fields + 1] = {"Since", "day " .. day} end
    local items = {{kind = "card", text = name, sub = HOLDER, right = right, tone = tone, fields = fields}}
    for _, c in ipairs(clauses) do if c then items[#items + 1] = {kind = "text", text = c} end end
    if day then items[#items + 1] = {kind = "text", tone = "quiet", text = "Accepted in the app on day " .. day .. "."} end
    return {id = id, group = group, name = name, sub = sub, tone = tone, items = items, app = app and "economy." .. app, path = path}
  end
  local function number(letter, no) return string.format("%s-%s%02d", letter, who:sub(-3), no or 1) end
  local function untilDay(day) local k = (day - my.days - 1) % 7 + 1; return k == 1 and "tomorrow" or "in " .. k .. " days" end      -- a day of the week newDay bills on
  local function lateClause()
    local more = cfg.interest > 0 and ", then " .. cfg.interest .. " % more each day" or ""
    if cfg.lateAfter ~= 2 then return string.format("Not paid after %d days: $%d on top%s, and fifteen points off your credit score.", cfg.lateAfter, cfg.lateFee, more) end
    return string.format("Not paid after two days: $%d on top%s, and fifteen points off your credit score.", cfg.lateFee, more)
  end
  local function state(from, what)                -- is that bill still there; several together have lost their name
    for _, b in ipairs(my.bills) do if b.from == from and b.what == what then return "open", b.age >= cfg.lateAfter and "bad" or "warn" end end
    return "settled", "good"
  end
  local function papersOf()
    local list, f, L, time = {}, level(), life(), per()
    local function due(day) return monthly() and "tomorrow" or untilDay(day) end
    local home = ownHome()
    local function put(p, more) for _, i in ipairs(more or {}) do p.items[#p.items + 1] = i end list[#list + 1] = p end
    local rises = "The price follows the price level" .. (cfg.grow and not monthly() and " and what you own, up to three times as much." or ".")
    if my.signed.lease and rents() then
      local rent = money(round(L[3] * f))
      put(paper("lease", "Home", "Rental contract", rent .. time, "valid", "good", {{"Landlord", "The landlord"}, {"Tenant", HOLDER}, {"Number", number("R")}, {"Rent", rent .. time}, {"Next rent", due(0)}},
        {(monthly() and "A day counts as a month here: the rent is due every day. " or "The rent is due every seven days. ") .. rises, lateClause() .. " Nobody is put out for it, but the debt stays.", "It ends by itself when you own a home. Electricity and water come on top."}),
        {{text = "End this contract", act = "end", danger = true, confirm = "End the rental contract? Then there is no rent, electricity or water to pay, and no flat."}})
    elseif L[3] > 0 and my.noflat and home == 0 then
      local rent = money(round(L[3] * f))
      list[#list + 1] = {id = "flat", group = "Home", name = "A flat to rent", sub = "You have none", tone = "quiet", items = {{kind = "head", text = "Flat, furnished", right = rent, sub = monthly() and "a day, electricity and water on top" or "a week, electricity and water on top"},
        {kind = "text", text = "You gave notice. Your lifestyle has room for a flat again whenever you like."},
        {kind = "button", text = "Accept the contract", act = "rent", confirm = "Rent the flat for " .. rent .. time .. "?"}}}
    end
    if home > 0 then
      local tax = money(round(home * PROPERTY_TAX))
      put(paper("property", "Home", "Property tax", tax .. " a week", "in force", "quiet", {{"Office", "County"}, {"Value of your homes", money(home)}, {"Tax", tax .. " a week"}, {"Next bill", untilDay(6)}},
        {"One per cent of what your homes are worth, each week. Furniture counts by half its price.", lateClause()}, "taxes"))
    end
    if home > 0 or not my.noflat then
      for _, u in ipairs({{"power", "Electricity", "Leonida Power", L[4], 2, "Between 80 and 130 % of it, by what you used."}, {"water", "Water", "City water", L[5], 4, "Between 90 and 110 % of it, by what you used."}}) do
        if u[4] > 0 then
          local sum = money(round(u[4] * f))
          put(paper(u[1], "Home", u[2], "About " .. sum .. time, "valid", "good", {{"Supplier", u[3]}, {"Customer", HOLDER}, {"Number", number(u[2]:sub(1, 1))}, {"Roughly", sum .. time}, {"Next bill", due(u[5])}},
            {u[6] .. " " .. rises, lateClause(), "It belongs to your flat or home and to your lifestyle."}))
        end
      end
    end
    put(paper("account", "Money", "Account terms", my.frozen > 0 and "Frozen for " .. my.frozen .. " days" or "Your bank account", my.frozen > 0 and "frozen" or "in order", my.frozen > 0 and "bad" or "good",
      {{"Bank", "Leonida account"}, {"Holder", HOLDER}, {"Number", number("A")}, {"Credit score", tostring(my.score)}},
      {cfg.fees and string.format("The account costs $%d a week, nothing from %s in the account and invested. A cash machine takes $%d.", ACCOUNT_FEE, money(FREE_FROM), MACHINE_FEE) or "The account and cash machines cost nothing.",
       WATCH[cfg.watch] > 0 and string.format("From %s at once, or several deposits just below it, we have to report you. Too much of it, and the account is frozen for %d days.", money(REPORT), FROZEN_DAYS) or "Deposits are not looked at.",
       "Money held in a freeze comes back when it is over."}, "bank"))
    if my.loan then
      local l = my.loan
      local next = math.ceil(l.left / l.days) + math.ceil(l.left * l.rate)
      put(paper("loan", "Money", "Loan agreement", money(l.left) .. " left", l.days == 1 and "1 instalment left" or l.days .. " instalments left", "warn",
        {{"Lender", "Bank"}, {"Borrower", HOLDER}, {"Number", number("K")}, {"Borrowed", l.amount > 0 and money(l.amount) or "-"}, {"Still open", money(l.left)}, {"Interest", string.format("%.1f %% a day", l.rate * 100)}, {"Next instalment", money(next)}},
        {"One instalment a day with the interest on what is left. It comes as a bill.", lateClause(), "You can pay it back at any time, in one sum and in cash. That lifts your credit score by ten points."}, "bank", "loan"))
    end
    for _, t in ipairs(my.terms) do
      put(paper("term" .. t.no, "Money", "Fixed deposit " .. t.no, money(t.amount) .. ", " .. (t.days == 1 and "ready tomorrow" or t.days .. " days to go"), "running", "good",
        {{"Bank", "Leonida account"}, {"Number", number("F", t.no)}, {"Paid in", money(t.amount)}, {"Worth now", money(t.now)}, {"Interest", string.format("%.1f %% a day", t.rate * 100)}, {"Days to go", tostring(t.days)}},
        {"When the time is up, all of it goes to your savings.", "Taken out early, you get back what you paid in, without the interest."}, "invest", "terms"))
    end
    for _, a in ipairs(my.assessed) do
      local how, tone = state("Leonida tax office", a.what or string.format("%d %% of $%d", a.rate, a.income))
      list[#list + 1] = {id = "tax" .. a.day, group = "Money", name = "Tax assessment, day " .. a.day, sub = money(a.tax) .. " income tax", tone = tone, app = "economy.taxes", items = {
        {kind = "card", text = "Income tax", sub = HOLDER, right = how, tone = tone, fields = {{"Office", "Leonida tax office"}, {"Day", tostring(a.day)}, {"Income", money(a.income)}, {"Rate", a.rate .. " %"}, {"Tax", money(a.tax)}}},
        {kind = "text", text = "Income is what your wallet and account grew by together. Money you only moved between them is not taxed."}, {kind = "text", text = lateClause()}}}
    end
    if my.insured then
      local sum = money(healthPrice())
      put(paper("health", "Insurance", "Health insurance", sum .. " a day", "valid", "good", {{"Insurer", "Health insurance"}, {"Insured", HOLDER}, {"Number", number("H")}, {"Premium", sum .. " a day"}, {"We pay", math.floor(COVER * 100 + .5) .. " %"}},
        {"We pay four fifths of every medical bill: clinics, the emergency room and the ambulance. The rest is yours.",
         "Not covered: bills from before, what you buy at a clinic to take away, and the doctor of somebody you hit.", rises}),
        {{text = "End this contract", act = "end", danger = true, confirm = "Cancel the health insurance? Medical bills are all yours from then on."}})
    end
    if my.carInsured then
      local cars = carCount()
      local sum = money(round((M and M.premium() or CAR_INSURANCE) * cars * (1 + (M and M.points() or my.points) * 0.05)))
      put(paper("carins", "Insurance", "Car insurance", cars == 0 and "No car is registered" or sum .. " a week", cars == 0 and "no car" or "valid", cars == 0 and "warn" or "good",
        {{"Insurer", "Car insurance"}, {"Insured", HOLDER}, {"Number", number("C")}, {"Cars", tostring(cars)}, {"Premium", sum .. " a week"}, {"Next bill", untilDay(5)}},
        {string.format("$%d a week for each registered car, and 5 %% more for each point on your licence.", round(M and M.premium() or CAR_INSURANCE)),
         "Settling an accident, or the doctor of somebody you hit, costs you $50 at most, in a car that is registered.", "Not covered: a service, fines, and cars that are not registered."}),
        {{text = "End this contract", act = "end", danger = true, confirm = "Cancel the car insurance? Without it the police write a fine."}})
    end
    return list
  end
  local function carsOf()
    local keys, list = {}, {}
    for k in pairs(my.cars) do keys[#keys + 1] = k end
    table.sort(keys)
    for _, k in ipairs(keys) do
      list[#list + 1] = paper("car:" .. k, "Vehicles", my.cars[k], my.carInsured and "Registered, insured" or "Registered, not insured", my.carInsured and "insured" or "not insured", my.carInsured and "good" or "warn",
        {{"Office", "Motor vehicle office"}, {"Owner", HOLDER}, {"Road tax", money(ROAD_TAX) .. " a week"}, {"Next bill", untilDay(5)}}, {"The office knows a car by its model: every car like this one counts as yours.", "Without a registration the police write a fine."}, "papers", "cars")
      local items = list[#list].items
      items[#items + 1] = {text = "Take it off the register", act = "off", danger = true, confirm = "Take it off? Then it has no papers any more."}
    end
    return list
  end
  vh.on("docs_ask", function()
    if not my then return end
    HOLDER = holder()
    vh.emit("docs", {from = "economy", list = papersOf()})
    vh.emit("docs", {from = "economy.cars", list = carsOf()})      -- on its own: an event has room for 32 KiB
  end)
  vh.on("doc_do", function(_, v)
    if not my or type(v) ~= "table" then return end
    if v.from == "economy.cars" and v.act == "off" then
      local key = tostring(v.id):match("^car:(.+)$")
      if not key or not my.cars[key] then return end
      vh.notify("Motor vehicle office: the car is no longer registered")
      my.cars[key], my.signed[v.id] = nil, nil
    elseif v.from ~= "economy" then return
    elseif v.id == "lease" and v.act == "end" then
      my.noflat, my.signed.lease = true, nil
      book("rental contract ended")
      vh.notify("Landlord: your contract has ended. All the best")
    elseif v.id == "flat" and v.act == "rent" then
      my.noflat = false
      leaseCheck(math.max(vh.ticks(), leaseFrom))
      vh.notify("Landlord: the flat is yours")
    elseif v.id == "health" and v.act == "end" then insure(false, false); vh.notify("Health insurance: your contract has ended")
    elseif v.id == "carins" and v.act == "end" then insure(true, false); vh.notify("Car insurance: your contract has ended")
    else return end
    save()
    say()
  end)
end
-- The motor vehicle office in the phone's browser (Phone apps): the same page, for whoever looks there first.
vh.on("web_ask", function()
  if not my then return end
  local school = M and M.school()                 -- then the tests are its own, and only the cars are left here
  local items = {{kind = "text", text = school and "Papers of the state of Leonida. For licences go to the driving school." or "Licences and papers of the state of Leonida. Bring the vehicle you want to be tested in."}}
  for _, id in ipairs(school and {} or {"car", "gun", "boat", "pilot"}) do
    local l = LICENCES[id]
    items[#items + 1] = {text = l.name, sub = l.short, right = money(l.fee), act = id}
  end
  items[#items + 1] = {text = "Car registration", sub = "And road tax of $" .. ROAD_TAX .. " a week", right = money(REGISTER), act = "cars"}
  vh.emit("web_site", {from = "economy", id = "mvo", name = "Motor vehicle office", about = school and "Registration and road tax" or "Tests, permits, registration", items = items})
end)
vh.on("web_do", function(_, v)
  if type(v) == "table" and v.from == "economy" and vh.has("phone_open") then vh.phone_open("papers", v.act == "cars" and "cars" or "licence:" .. tostring(v.act)) end
end)
-- For better-life/parts/economy/main.lua, at the very end of the file (package shops, tested with it on a copy).
-- A counter or a machine of another part (Shops and counters): "bank_ask" -> "bank", what the bank knows; "bank_do" -> "bank_done", what is
-- wanted of it. The money moves the same way as in the bank app.
do
  local function tellBank()
    if not my then return end
    local bills = {}
    for i, b in ipairs(my.bills) do if i <= 30 then bills[i] = {id = b.id, from = b.from, what = b.what, left = b.left, late = b.age >= cfg.lateAfter} end end
    vh.emit("bank", {loan = my.loan and {left = my.loan.left, days = my.loan.days} or nil, limit = limit(), rate = rateNow(), offers = LOANS, bills = bills,
      savings = {id = "savings", sum = math.floor(my.put.savings)}, frozen = my.frozen, score = my.score})
  end
  vh.on("bank_ask", tellBank)
  vh.on("bank_do", function(_, v)
    if not my or type(v) ~= "table" then return end
    local sum, SAYS = math.tointeger(tonumber(v.sum)) or 0, "The bank says no. Your phone has the reason"
    local why = my.frozen > 0 and "Your account is frozen for " .. my.frozen .. " more days" or nil
    if why or sum < 1 then why = why or "There is nothing to pay"
    elseif v.act == "borrow" then
      why = my.loan and "You still have a loan" or "That sum is not on offer"
      for i, l in ipairs(LOANS) do if l == sum and not my.loan then borrow(i); why = not my.loan and SAYS or nil end end
    elseif v.act == "repay" then
      repay()
      why = my.loan and SAYS or nil
    elseif v.act == "pay" then
      local b = billOf(v.of)
      why = (not b or b.left ~= sum) and "Your bills have changed, look again" or fromAccount(sum, {kind = "bills", list = {{b.id, sum}}, to = b.from})
    elseif v.act == "save" then why = owe() > 0 and "Pay your open bills first" or fromAccount(sum, {kind = "fund", id = "savings", name = "Savings"})
    elseif v.act == "unsave" then
      why = sum > my.put.savings and "There is not that much in it" or transferStart(false, sum, {kind = "fundOut", id = "savings", name = "Savings"})
      if not why then my.put.savings = my.put.savings - sum; save() end
    else why = "The bank does not do that" end
    vh.emit("bank_done", {id = v.id, ok = why == nil, why = why})
    tellBank()
  end)
end
