-- Test of Backroom (docs/mod-tests.md): offers, a parcel, cheats and traps, the car they want. It spawns nothing and costs the test's
-- money only. The real case and car beside a road are the release test "Backroom: parcel and car" (menu/backroom_probe.inc).
-- As if nobody had come for a long time and no trouble was near: what the shared gap (stage.lua) keeps.
local function long_ago(chunk)
  for _, k in ipairs({"calledAt", "harmAt", "restAt", "sceneAt"}) do T.set(k, -1e9, chunk or "=stage") end
  T.set("turns", {}, chunk or "=stage")
end
local STARS = "PLAYER::GET_PLAYER_WANTED_LEVEL"
local s                                          -- the situation
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function my() return T.need("my") end
local function job() return T.get("job") end
local function run() T.wait(2200) end             -- one look of the part at it: every 2 s without a job
local function begin()
  s = {at = {x = 0, y = 0, z = 0}, stars = 0, guns = 0, speed = 0.0}
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return s.at end)
  T.fake("ENTITY::IS_ENTITY_DEAD", false)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return s.speed end)
  T.fake(STARS, function() return s.stars end)
  T.fake("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", function(_, n) s.raised = n end)
  T.fake("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", function() s.stars = 0 end)
  T.fake("PED::IS_PED_ON_FOOT", function() return not s.sits end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return s.sits and me() or nil end)      -- the car of these tests: you yourself
  for _, k in ipairs({"VEHICLE::SET_VEHICLE_ENGINE_ON", "VEHICLE::SET_VEHICLE_DOORS_LOCKED"}) do T.fake(k, nil) end
  T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", function() return s.body or 1.0 end)
  T.fake("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", function() return s.engine or 1.0 end)
  T.fakeVh("mission", function() return s.mission == true end)
  T.fakeVh("model_name", function() return "player_one" end)
  T.fakeVh("road_near", function(p) if s.noRoad then return nil end return {x = p.x, y = p.y, z = 0}, 90 end)
  T.fakeVh("spawn_object", function() return nil end)                                       -- no case: the place alone is enough
  T.fakeVh("spawn_vehicle", function() return nil end)
  T.fakeVh("give_weapon", function() s.guns = s.guns + 1 return true end)
  T.keep(T.need("cfg"))
  T.till(4000, function() return T.get("my") ~= nil end)
  local was = my()
  T.later(function() if job() then T.need("endJob")() end T.set("my", was) T.need("save")() end)
  T.set("my", {standing = 50, heat = 0, day = T.need("today")(), days = 5, salt = 1000, owed = 0, deals = 0, cheated = 0, cars = 0, sold = {}, offers = {}, msgs = {}, count = 5})
  T.set("spots", {})
  T.need("rollDay")()
  T.need("cfg").cheats, T.need("cfg").traps, T.need("cfg").time = false, false, 100
  T.purse(20000, 0)
  T.mark()
end
local function offer(id) for _, o in ipairs(my().offers) do if o.id == id then return o end end end
local function buy(id) T.need("buy")(offer(id)) return job() end
local function there() s.at = {x = job().at.x, y = job().at.y, z = 0} T.till(5000, function() return not job() or job().prompt or job().inside end) end

T.case("a day's offers", function()
  begin()
  local list, seen, fair = T.need("shown")(), {}, true
  for _, o in ipairs(list) do fair = fair and not seen[o.id] and o.price >= 20 and o.price < 8000 and o.trust >= 30 and o.trust <= 97 seen[o.id] = true end
  T.ok("four to seven, each once, with a price and a trust", #list >= 4 and #list <= 7 and fair, #list .. " offers")
  T.ok("no papers without Economy", not seen.licence and not seen.permit and not seen.points)
  local first = {}
  for i, o in ipairs(my().offers) do first[i] = o.id .. o.price end
  T.need("rollDay")()
  local same = true
  for i, o in ipairs(my().offers) do same = same and first[i] == o.id .. o.price end
  T.ok("the same day has the same offers", same)
  my().heat = 40
  T.press("Test: a new day")
  T.ok("a new day: other offers, less heat", my().heat == 25 and my().days == 6, "heat " .. my().heat)
  my().day = -1 run() T.ok("a day slept away is no new one", my().days == 6, "day " .. my().days)
  T.set("lived", 2400) run() T.ok("after 40 minutes of play it is", my().days == 7, "day " .. my().days)
end)
T.case("a parcel from paying to taking it", function()
  begin()
  local price = offer("pistol").price
  if not T.ok("bought", buy("pistol") ~= nil, T.notices()) then return end
  local d = math.sqrt(job().at.x ^ 2 + job().at.y ^ 2)
  T.near("paid at once", 20000 - vh.cash(), price, 0)
  T.ok("250 to 900 m away", d >= 240 and d <= 910, string.format("%.0f m", d))
  T.ok("more heat, and gone for today", my().heat == 12 and my().sold.pistol, "heat " .. my().heat)
  run()
  T.ok("the line at the top", (T.task("job") or ""):find("The parcel", 1, true) ~= nil, tostring(T.task("job")))
  T.need("buy")(offer("revolver"))
  T.ok("one thing at a time", T.told("One thing at a time"), T.notices())
  there()
  T.ok("nothing yet, the key is offered", s.guns == 0 and T.told("Take the parcel"), T.notices())
  T.answer("use") run()
  T.ok("the gun is yours", s.guns == 1 and job() == nil and my().deals == 1, s.guns .. " guns")
  T.ok("they trust you more, and the line is gone", my().standing == 54 and T.task("job") == nil, "standing " .. my().standing)
end)
T.case("a forged paper and an older save", function()                -- how a load is told and asked about: better-life/parts/car-trade/test.lua
  begin() local R = T.need("receipts")
  local function empty() for i = #R.list, 1, -1 do R.list[i] = nil end end T.later(empty) empty()
  local function undo(from) for i, e in ipairs(R.list) do if i >= (from or 1) then e.open, e.unpaid = true, true end end T.emit("purchases_answer", {how = "undo"}) T.wait(100) end
  local function papers(on) T.emit("economy", {papers = {licence = on, forged = on}}) T.wait(60) end T.later(function() T.set("papersAt", -99999) end)
  papers(false) my().offers[1] = {id = "licence", seller = 1, trust = 90, price = 850} if not T.ok("bought", buy("licence") ~= nil, T.notices()) then return end
  T.ok("not before you have it", #R.list == 0, #R.list .. " entries") T.need("outcome")() T.ok("then it is written down", #R.list == 1 and R.list[1].kind == "paper" and R.list[1].sum == 850, #R.list .. " entries")
  papers(true) T.mark() undo() local k, v = T.sent("forged_found") T.ok("undone: whoever keeps the papers takes it away", k == 1 and v.what == "car" and #R.list == 0, k .. " times")
end)
T.case("cheated, trapped, too late, called off", function()
  begin()
  buy("pistol").cheat = true
  there() T.answer("use") run()
  T.ok("an empty parcel", T.told("the parcel is empty") and s.guns == 0 and my().cheated == 1, T.notices())
  my().heat = 80
  buy("revolver").trap = true
  there() T.answer("use") T.wait(1500)
  T.ok("a trap: two stars at high heat", s.raised == 2 and T.told("It was a trap") and s.guns == 0, tostring(s.raised) .. " stars")
  T.ok("and half of the heat is gone", my().heat <= 46 and my().heat >= 40, "heat " .. my().heat)
  local before = vh.cash()
  buy("shotgun").till = vh.ticks()
  run()
  T.ok("too late: gone, and the money too", job() == nil and T.told("too late") and vh.cash() == before - offer("shotgun").price, T.notices())
  before = vh.cash()
  buy("smg") s.mission = true run()
  T.till(9000, function() return vh.cash() == before end)
  T.ok("a mission begins: your money comes back", job() == nil and vh.cash() == before, before - vh.cash() .. " missing")
  local n, back = T.sent("untaxed") T.ok("and it is no income", n >= 1 and back.amount == offer("smg").price and T.sent("income") == 0, n .. " times")
  s.mission = false
  T.ok("and it can be bought again", not my().sold.smg)
end)
T.case("why nothing can be bought", function()
  begin()
  local o = offer("pistol")
  for what, set in pairs({["Not while the police are after you"] = function() s.stars = 1 end, ["Not during a mission"] = function() s.mission = true end,
      ["Not enough cash in your wallet"] = function() T.purse(5, 0) end, ["Gone, come back tomorrow"] = function() my().sold.pistol = true end}) do
    s.stars, s.mission = 0, false my().sold = {} T.purse(20000, 0) set()
    T.ok(what, T.need("blocked")(o) == what, tostring(T.need("blocked")(o)))
  end
  s.stars, s.mission, s.noRoad = 0, false, true my().sold = {} T.purse(20000, 0)
  T.need("buy")(o)
  T.ok("no road near: nothing paid", vh.cash() == 20000 and T.told("no quiet place"), T.notices())
  T.need("cfg").traps = true
  T.near("2 in 100 traps at first", T.need("trapChance")(), 2, 0.01)
  my().heat = 100
  T.near("37 in 100 at full heat", T.need("trapChance")(), 37, 0.01)
end)
T.case("a word at headquarters", function()
  begin()
  s.stars = 2
  if not T.ok("bought with stars", buy("word") ~= nil, T.notices()) then return end
  job().till = vh.ticks()
  run()
  T.ok("nobody looks for you any more", s.stars == 0 and my().deals == 1, s.stars .. " stars")
end)
T.case("the car they want", function()
  begin()
  local real = T.need("fits") T.later(function() T.set("fits", real) end)
  T.set("fits", function() return s.right == true end)
  my().order = {kind = 1, seller = 1, pay = 1000}
  T.press("Bring them the car")
  if not T.ok("taken on", job() ~= nil and job().kind == "order", T.notices()) then return end
  s.sits = true there()
  T.ok("another car is not theirs", job() ~= nil and job().car == nil)
  s.right = true run() run()
  T.ok("the right one: get out", T.told("get out and leave the keys"), T.notices())
  s.body, s.engine, s.sits = 0.5, 0.5, false
  local before = vh.cash()
  run() run()
  T.till(9000, function() return vh.cash() > before end)
  T.near("half a car: 65 % of the price", vh.cash() - before, 650, 10)
  T.ok("done for today, and they trust you more", job() == nil and my().order.done and my().cars == 1 and my().standing == 56, "standing " .. my().standing)
  local was = T.need("wage") T.set("wage", function(sum) return sum // 2 end) my().order = {kind = 1, seller = 1, pay = 1000} T.ok("less while the money is balanced", tostring(T.says("They are looking for")):find("$500", 1, true) ~= nil, T.says("They are looking for")) T.set("wage", was) my().order.done = true
  T.press("Bring them the car")
  T.ok("no second one today", job() == nil and T.told("They have their car for today"), T.notices())
end)

-- ---------------------------------------------------------------- what came with 0.2 (more.lua)
local function more() return T.need("M") end
local function luck(percent)                     -- what math.random(100) brings, anything else its lowest
  local was = math.random
  math.random = function(a, b) if not a then return .99 elseif a == 100 and not b then return percent end return b and a or 1 end
  T.later(function() math.random = was end)
end
local function clock(h) s.hour = h T.fake("CLOCK::GET_CLOCK_HOURS", function() return s.hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0) T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 4) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return s.date or 10 end) my().day = s.date or 10 end
local function plain(id) local o = offer(id) o.seller, o.price, o.hag, o.said = 1, 500, nil, nil return o end      -- the patient one, a round price

T.case("eight sellers with a memory", function()
  begin() clock(12)
  local M, fields = more(), 0
  for i = 1, 8 do local h = M.hist(i) if #M.WHO[i].about > 30 and M.friend(i) == 0 and h.deals == 0 then fields = fields + 1 end end
  T.ok("eight, each with a story, all strangers", fields == 8 and M.bond(1) == "a stranger", fields .. " of 8")
  for _ = 1, 4 do M.over({kind = "drop", seller = 1, id = "pistol"}, "good") end
  T.ok("four good deals: trust 8 higher", M.friend(1) == 8 and M.bond(1) == "likes you", M.friend(1) .. ", " .. M.bond(1))
  M.over({kind = "drop", seller = 1}, "cheat") M.over({kind = "drop", seller = 1}, "late") T.ok("cheated 3 less, late 5 less", M.friend(1) == 0, tostring(M.friend(1)))
  M.over({kind = "drop", seller = 6}, "late") T.ok("with the punctual one late counts twice", M.friend(6) == -10 and M.bond(6) == "bad blood", M.friend(6) .. ", " .. M.bond(6))
  M.over({kind = "drop", seller = 8}, "good") T.ok("the talkative one: three more heat", my().heat == 3, "heat " .. my().heat)
  local own, all = 0, 0
  for d = 1, 40 do my().days = d T.need("rollDay")() for _, o in ipairs(my().offers) do all = all + 1 local w = M.WHO[o.seller].field if w == "any" or w == ({pistol = "guns", revolver = "guns", shotgun = "guns", smg = "guns", rifle = "guns", vest = "aid", aid = "aid", licence = "papers", permit = "papers", points = "papers", word = "words", tip = "tips", car = "cars"})[o.id] then own = own + 1 end end end
  T.value("goods sold by somebody who knows about them", string.format("%d of %d", own, all)) T.ok("most goods come from somebody who knows about them", own / all > .6 and own / all < .95, own .. " of " .. all)
  T.need("save")() local was = my() T.set("who", nil) T.need("load")(me()) T.ok("kept in the store", my() ~= was and my().people.s6.late == 1 and my().people.s1.deals == 4, "")
  local p = T.phone("market", "people") T.ok("a page for all eight", #p == 8 and p[1].open == "who:1", #p .. " rows") p = T.phone("market", "who:1") T.ok("and one for each", p[3].right == "4" and p[4].right == "1", tostring(p[3].right)) T.shot("a seller")
end)

T.case("haggling", function()
  begin() clock(12)
  local M, o = more(), plain("pistol")
  T.ok("the odds of the three steps", M.odds(o, 1) == 80 and M.odds(o, 2) == 53 and M.odds(o, 3) == 27, M.odds(o, 1) .. ", " .. M.odds(o, 2) .. ", " .. M.odds(o, 3))
  luck(50) local p = T.phone("market", "haggle:pistol") T.ok("three buttons with their odds", p[2].kind == "button" and p[2].sub == "80 in 100 say yes", tostring(p[2].sub)) T.shot("haggling")
  p[3].on() T.ok("20 % less", o.price == 400 and T.phone("market", "haggle:pistol")[2].kind == "text", "$" .. o.price)
  M.haggle(o, 3) T.ok("the second try fails, the price stays", o.price == 400 and M.haggleWhy(o) == "You have asked already", "$" .. o.price) M.haggle(o, 1) T.ok("no third one", o.price == 400, "$" .. o.price)
  o = plain("smg") luck(35) M.haggle(o, 3) T.ok("too greedy: gone for today", my().sold.smg == true and o.price == 500, "") o = plain("rifle") o.seller = 4 T.ok("one of them never haggles", M.haggleWhy(o) == "They say a price once", tostring(M.haggleWhy(o)))
  local before = vh.cash() T.need("cfg").cheats = false T.need("buy")(offer("pistol")) T.ok("and the new price is what you pay", before - vh.cash() == 400, "$" .. before - vh.cash())
end)

T.case("credit: in time, late, and never", function()
  begin() clock(12) luck(50)
  local M, o = more(), plain("pistol")
  T.ok("not for a stranger", M.creditWhy(o) == "After two good deals with them", tostring(M.creditWhy(o))) M.hist(1).deals = 2 T.ok("after two deals", M.creditWhy(o) == nil, tostring(M.creditWhy(o)))
  T.purse(0) T.mark() T.need("buy")(o, "credit") local c, _, d = my().credit, T.sent("date_add")
  T.ok("nothing paid, $580 owed, a date for it", vh.cash() == 0 and c and c.sum == 580 and job().credit and not job().cheat and d.hour == 12, "$" .. (c and c.sum or 0))
  there() T.answer("use") run() T.ok("the goods are yours", s.guns == 1 and job() == nil, s.guns .. " guns")
  T.ok("no second credit", M.creditWhy(plain("smg")) == "Pay your debt first", tostring(M.creditWhy(plain("smg")))) local p = T.phone("market", "debt") T.ok("the page says when", p[1].sub == "due in about 123 minutes" and p[3].why == "Not enough cash in your wallet", tostring(p[1].sub)) T.shot("a debt")
  T.purse(1000) T.press("Pay your debt") T.ok("paid in time: a good deal more", my().credit == nil and vh.cash() == 420 and M.hist(1).deals == 4 and my().standing == 56, "$" .. vh.cash() .. ", standing " .. my().standing)
  -- late
  M.lend(plain("smg")) s.date, s.hour = 11, 10 T.mark() M.debt() T.ok("a message shortly before", T.told("in about fifteen minutes"), T.notices())
  s.hour = 13 T.mark() M.debt() T.ok("late: a quarter on top, and less trust", my().credit.sum == 730 and my().credit.late == 1 and M.hist(1).late == 1 and T.told("You are late"), "$" .. my().credit.sum) T.ok("they sell you nothing now", M.refuses(plain("rifle")) == "Pay your debt first", "")
  s.date = 12 M.debt() s.hour = 14 M.debt() T.ok("once more, then no more", my().credit.sum == 910 and my().credit.late == 2, "$" .. my().credit.sum) s.date = 14 long_ago() T.fakeVh("paused", function() return false end) M.debt() T.wait(60)
  T.ok("then one call, yes or no", my().credit.sum == 910 and T.panel() ~= nil and T.panel().kind == "call", T.panel() and T.panel().kind or "none") T.purse(2000) T.answer("yes") T.wait(60) T.ok("paid at last, no friend for it", my().credit == nil and vh.cash() == 1090 and M.hist(1).deals == 4, "$" .. vh.cash())
  -- not your fault
  T.purse(5000) M.hist(1).late = 0 my().sold = {} T.need("buy")(plain("shotgun"), "credit") s.mission = true run() T.ok("a mission begins: nothing is owed", my().credit == nil and vh.cash() == 5000, "$" .. vh.cash()) s.mission = false
  T.need("buy")(plain("shotgun"), "credit") T.emit("player_spawned", {}) T.wait(60) T.ok("a save is loaded: nothing is owed", my().credit == nil and job() == nil, "")
end)

local function meet(trap)
  local M, o = more(), plain("pistol")
  M.hist(1).deals = 3 T.need("buy")(o, "meet") if job() then job().trap = trap end
  return M, o
end
local function near(d) s.at = {x = job().at.x + d, y = job().at.y, z = 0} run() end

T.case("a meeting in person", function()
  begin() clock(12) luck(50) local M = meet(false)
  T.ok("by day for the full price", job() ~= nil and job().cost == 500, T.notices()) if job() then T.need("endJob")() end M.hist(1).deals = 0 clock(23) T.ok("a stranger at night: 5 % less", M.meetPrice(plain("pistol")) == 480, "$" .. M.meetPrice(plain("pistol"))) meet(false)
  if not T.ok("agreed, nothing paid yet", job() ~= nil and job().kind == "meet" and vh.cash() == 20000 and job().cost == 430, "$" .. (job() and job().cost or 0)) then return end
  T.mark() near(100) T.wait(300) T.value("the seller", job().q and "stands there" or "place only") near(40) T.ok("the place looks quiet", T.told(M.CALM[1]), T.notices())
  near(2) T.ok("a key to talk", T.told("Talk to Grey Heron"), T.notices()) T.shot("a meeting") T.answer("use") T.wait(60) T.ok("they talk", T.panel() and T.panel().kind == "talk" and #T.panel().options == 7, "")
  T.answer("less") T.wait(300) T.ok("one step cheaper", job().cost == 380, "$" .. job().cost) T.answer("chat") T.wait(300) T.ok("a word about the business", T.told("a deal was a handshake"), T.notices())
  T.answer("pay") T.wait(60) run() T.ok("you see what you buy: paid and in your hand", s.guns == 1 and vh.cash() == 19620 and M.hist(1).deals == 4 and job() == nil, "$" .. vh.cash()) T.ok("somebody you know now", T.sent("known_add") == 1, "")
end)

T.case("a trap, seen in time and not", function()
  begin() clock(23) luck(50) local M = meet(true) T.mark() near(40) T.ok("a sign", T.told(M.BAD[1]), T.notices()) near(20) T.ok("and a second one", T.told(M.BAD[2]), T.notices())
  near(160) T.ok("turned back: nothing lost, and they thank you", job() == nil and vh.cash() == 20000 and my().standing == 53 and s.raised == nil and T.told("That was not me"), T.notices())
  my().sold = {} my().heat = 0 meet(true) near(40) near(2) T.answer("use") T.wait(60) T.mark() T.answer("pay") T.wait(1500) local n, off = T.sent("offence")
  T.ok("walked into it: one star, the money is gone, it is on record", s.raised == 1 and vh.cash() == 19570 and s.guns == 0 and n == 1 and off.grade == 2, "$" .. vh.cash())
end)

T.case("they remember how you treat them", function()
  begin() clock(23) luck(50) local M = more() local h = M.hist(1)
  T.need("buy")(plain("pistol"), "meet") T.ok("somebody comes for the first deal", job() ~= nil and job().kind == "meet" and job().cost == 480, T.notices()) job().trap = false
  near(40) near(2) T.mark() T.answer("use") T.wait(60) T.ok("they do not know you yet", T.panel().text:find("from the phone", 1, true) ~= nil, T.panel().text)
  T.answer("heard") T.wait(300) T.ok("what they look for tomorrow", my().next == 1 and T.panel().text:find("a pickup", 1, true) ~= nil, T.panel().text)
  T.answer("tip") T.wait(100) local _, e = T.sent("expense") local n, g = T.sent("gun_buy") T.ok("a tenth on top: paid, and remembered", vh.cash() == 20000 - 530 and h.warm == 2 and h.mem == "tip" and e.t == T.need("minute")() and s.guns == 1, "$" .. vh.cash())
  do local k, o = T.sent("gun_got") T.ok("and which gun it was, once it is yours", k == 1 and o.key == g.key and o.from == "backroom" and type(o.hot) == "boolean", k .. " told") end
  T.ok("whoever keeps the list of your guns hears of it", n == 1 and g.from == "backroom" and g.price == 530, n .. " told") T.need("rollDay")() T.ok("and the word was true", my().order.kind == 1 and my().next == nil, tostring(my().order.kind))
  h.deals = 3 my().sold = {} T.need("buy")(plain("pistol"), "meet") job().trap = false near(40) near(2) T.answer("use") T.wait(60) T.ok("greeted by it", T.panel().text == M.MEMORY.tip, T.panel().text) T.shot("somebody who knows you")
  T.answer("walk") T.wait(300) T.ok("a quarter less, and they mind", job().cost == 320 and h.warm == 1, "$" .. job().cost) T.answer("pay") T.wait(100) T.ok("a name of their own", h.named == true and M.name(1) == "Abel" and T.told("my name is Abel"), T.notices())
  T.need("save")() T.set("who", nil) T.need("load")(me()) h = M.hist(1) T.ok("kept in the store", h.named and h.warm == 1 and h.met == 2 and h.mem == "hard", tostring(h.warm))
  -- a wait for nothing, and an envelope
  h.deals, h.warm = 0, 0 my().sold = {} T.need("buy")(plain("pistol"), "meet") job().trap = false job().till = 0 run() T.ok("nobody came: they waited in the cold", job() == nil and h.mem == "noshow" and M.friend(1) == -5, tostring(M.friend(1)))
  local p = T.phone("market", "who:1") T.ok("an envelope makes it good", p[#p].text == "Send an envelope, $200" and p[#p].why == nil, tostring(p[#p].text)) T.purse(1000) p[#p].on() T.ok("paid once", vh.cash() == 800 and M.friend(1) == 0 and h.mem == "sorry", tostring(M.friend(1))) M.sorry(1) T.ok("not twice", vh.cash() == 800, "$" .. vh.cash())
  local S2 = T.need("S", "=more") T.keep(S2) local q S2.person = function(o) q = {ped = me(), gone = o.gone} return q end S2.keep = function() return "0x1" end S2.leave = function() end
  local function meets(trap) my().sold = {} T.need("buy")(plain("pistol"), "meet") job().trap = trap M.tickMeet(job(), 40) T.wait(30) T.mark() return job() and job().q end
  if T.ok("somebody stands there", meets(false) == q and q ~= nil) then q.gone("dead", q) T.ok("the seller dies before the deal: over, nothing paid", job() == nil and T.told("nobody is left to deal with"), T.notices()) end
  if meets(false) then q.gone("time", q) T.ok("or goes home", job() == nil and T.told("did not wait any longer"), T.notices()) end
  meets(true) M.tickMeet(job(), 2) T.answer("use") T.wait(60) T.answer("go") T.wait(60) T.ok("a trap you spoke to: they do not say that you stayed away", job() == nil and T.told("did not buy anything") and not T.told("did not come closer"), T.notices())
  h.late, h.warm = 3, 0 T.ok("with very bad blood they do not come", M.meetWhy(plain("pistol")) == "They do not want to see you", tostring(M.meetWhy(plain("pistol"))))
end)

T.case("a warning, the buyer of the car, and a cell", function()
  begin() clock(12) luck(50) local M = more() local h = M.hist(1) h.deals = 4
  T.purse(1000) T.need("buy")(plain("pistol")) job().trap, job().cheat = true, false s.at = {x = job().at.x + 200, y = job().at.y, z = 0} T.mark() run() T.ok("a friend warns you, and the money comes back", job() == nil and T.told("not my parcel") and vh.cash() == 1000 and my().sold.pistol, "$" .. vh.cash()) local _, u = T.sent("untaxed") T.ok("told as money back", u and u.amount == 500 and u.from == "backroom" and u.t ~= nil, "")
  local real = T.need("fits") T.later(function() T.set("fits", real) end) T.set("fits", function() return true end) T.fakeVh("paused", function() return false end)
  my().order = {kind = 1, seller = 1, pay = 1000} T.press("Bring them the car") s.at = {x = job().at.x + 100, y = job().at.y, z = 0} run() T.wait(200)
  if job().q then
    s.sits = true there() run() s.sits = false T.mark() run() T.till(9000, function() return T.panel() ~= nil end) T.ok("they take the car and say something to it", T.panel() ~= nil and #T.panel().options == 2, T.notices()) local had = vh.cash() T.answer("more") T.wait(100) T.set("nextPay", 0) T.till(9000, function() return my().owed == 0 end) T.ok("a tenth more", vh.cash() + my().owed > had and h.mem == "more", "$" .. vh.cash() - had)
  else T.game("somebody waits for the car", false, T.notices()) T.need("drop")() end
  T.purse(1000) my().sold = {} T.need("buy")(plain("smg")) T.emit("custody", {on = true}) T.till(12000, function() return job() == nil and vh.cash() == 1000 end) T.ok("locked up: called off, the money is back", job() == nil and vh.cash() == 1000, "$" .. vh.cash()) T.ok("and nothing starts there", T.need("notNow")() == "Not while you are locked up", "") T.emit("custody", {on = false}) T.wait(60) T.ok("until you are out", T.need("notNow")() == nil, "") T.purse(1000) my().sold = {} T.need("buy")(plain("smg")) T.ok("paid", job() ~= nil and vh.cash() < 1000, "$" .. vh.cash()) T.emit("player_died", {}) T.set("nextPay", 0) T.till(6000, function() return job() == nil and vh.cash() == 1000 end) T.ok("you die on the way: called off, the money is back, once", job() == nil and vh.cash() == 1000 and my().owed == 0, "$" .. vh.cash())
end)

T.case("wishes for the car, and the street", function()
  begin() clock(12) luck(50) local M = more() local real = T.need("fits") T.later(function() T.set("fits", real) end) T.set("fits", function() return true end)
  my().order = {kind = 1, seller = 1, pay = 1000, wish = "night"} T.press("Bring them the car") T.ok("by night only", job() == nil and T.told("between 21:00 and 05:00"), T.notices())
  my().order = {kind = 1, seller = 1, pay = 1000, wish = "fast"} T.press("Bring them the car") T.ok("in a hurry: seven minutes instead of twelve", job() and job().total == 432000, tostring(job() and job().total)) T.need("drop")()
  my().order = {kind = 1, seller = 1, pay = 1000, wish = "good"} T.press("Bring them the car") s.sits, s.body, s.engine = true, .6, .6 there() run() s.sits = false T.mark() run()
  T.ok("60 % of it: refused", job() ~= nil and T.told("too battered: 60 %"), T.notices()) s.body, s.engine = .9, .9 local before = vh.cash() T.mark() run() T.till(9000, function() return vh.cash() > before end)
  T.near("repaired: taken", vh.cash() - before, 930, 1) local _, i = T.sent("income") T.ok("and told as dirty money", i.kind == "dirty" and i.sum == 930, i.kind)
  -- a tenth for the street
  local function parcel() T.purse(1000) my().sold, my().tollDay = {}, nil T.need("buy")(plain("pistol")) job().cheat, job().trap = false, false T.emit("area_name", {area = "Low Street", value = 12, known = true}) there() T.mark() T.answer("use") T.wait(60) end
  s.guns = 0 T.purse(1000) parcel() T.ok("somebody wants a tenth", T.told("a tenth of it is ours") and T.panel().options[1].right == "$50", T.notices()) T.answer("pay") T.wait(60) T.ok("paid, and the parcel is yours", s.guns == 1 and vh.cash() == 450, "$" .. vh.cash())
  T.purse(1000) luck(40) local bad, cheated = more().hist(1).bad, my().cheated parcel() T.answer("no") T.wait(60) T.ok("no, and they were faster: the seller did not cheat you", s.guns == 1 and job() == nil and T.told("they were faster than you") and my().cheated == cheated and more().hist(1).bad == bad, T.notices())
  my().sold, my().tollDay = {}, nil T.need("buy")(plain("pistol")) job().cheat, job().trap = false, false local went T.mark() more().toll(job(), function() went = true end) T.answer(nil, "scene") T.wait(30) T.ok("a scene closes the question: that is no refusal", went and not job().cheat and not T.told("they were faster"), T.notices()) T.need("drop")() T.purse(1000)
  luck(60) parcel() T.answer("no") T.wait(60) T.ok("no, and they let you go", s.guns == 2, s.guns .. " guns")
  T.toggle("The street wants its share", false) parcel() T.wait(60) T.ok("switched off: nobody asks", s.guns == 3, s.guns .. " guns")
end)

T.case("the fence", function()
  begin() clock(12) local M, bag = more(), {[1001] = 1, [1002] = 1, [1003] = 3}
  T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", 7) T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", function(_, id) return bag[id] or 0 end)
  T.fakeVh("goods", function(g) return ({valuables = {{hash = 1001, name = "A watch", kind = ""}}, cards = {{hash = 1002, name = "One card", kind = ""}, {hash = 1003, name = "Three cards", kind = ""}}})[g] or {} end)
  local took = true T.fakeVh("take_item", function(id) if took then bag[id] = bag[id] - 1 end return true, "ok" end) T.set("bagAt", -1e9, "=more")
  T.ok("off: no page", T.phone("market", "")[1] ~= nil and M.view("fence") == nil, "") T.toggle("A fence for things in your bag", true)
  local p = T.phone("market", "fence") T.ok("a watch, and two of the three cards", #p == 4 and p[2].text == "A watch" and p[3].text == "Three cards (2)", #p .. " rows") T.near("45 % at a standing of 50", M.share(), 45, 0) T.ok("$50 for it", M.worth(1001, 160) == 70 or M.worth(1001, 160) > 40, "$" .. M.worth(1001, 160)) T.shot("the fence")
  local before, pay = vh.cash(), M.worth(1001, 160) T.mark() p[2].on() T.till(12000, function() return vh.cash() > before end) T.ok("sold, and told", vh.cash() - before == pay and bag[1001] == 0 and select(2, T.sent("income")).kind == "dirty", "$" .. vh.cash() - before)
  took = false before = vh.cash() T.mark() M.fence({id = 1003, name = "Three cards", pay = 20}) T.wait(1800) T.ok("the game kept it: not paid", vh.cash() == before and T.told("the game kept it"), T.notices()) my().fenced = 6 T.ok("six a day", M.fenceWhy() == "Enough for today", tostring(M.fenceWhy()))
end)

T.case("a car beside the road", function()
  begin()
  local stand, waits, at, turn, skew, slide = T.need("stand"), 2, {x = 0, y = 0, z = 0}, 0, 0, 0
  T.fake("ENTITY::FREEZE_ENTITY_POSITION", nil) T.fake("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", true)
  T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", function() waits = waits - 1 return waits < 0 end)
  T.fake("PATHFIND::IS_POINT_ON_ROAD", function(p) return p.x < 4.2 end)      -- the lane runs north along x = 0, the road ends at 4.2 m
  T.fake("ENTITY::SET_ENTITY_COORDS", function(_, p) at = {x = p.x + slide, y = p.y, z = p.z} end) T.fake("ENTITY::GET_ENTITY_COORDS", function() return at end)
  T.fake("ENTITY::SET_ENTITY_HEADING", function(_, h) turn = h + math.rad(skew) end) T.fake("ENTITY::GET_ENTITY_HEADING", function() return turn end)
  T.fakeVh("road_near", function(p) return {x = 0, y = p.y, z = 0}, 0 end)
  local car, sets, done = me(), 0, nil
  local function park() done, waits = nil, 2 T.mark() stand(car, {x = 0, y = 0, z = 0}, 0, function(ok) done = ok end) end
  park() T.ok("not before the ground is there", at.x == 0 and done == nil, "x " .. at.x) T.till(5000, function() return done ~= nil end)
  T.ok("beside the road, not on it: 5.5 m from the lane, parallel", done == true and T.near and math.abs(at.x - 5.5) < .01 and turn == 0, string.format("%.1f m, %.2f rad", at.x, turn))
  skew = 13 park() T.wait(1100) skew = 0 T.till(5000, function() return done ~= nil end) T.ok("13 degrees off after a second: turned back", done == true and math.abs(turn) < .01, string.format("%.2f rad", turn))
  slide, at = 2, {x = 0, y = 0, z = 0} park() T.wait(1100) slide = 0 T.till(5000, function() return done ~= nil end) T.ok("something solid stood there: 20 m back along the lane", done == true and math.abs(at.y + 20) < .01 and math.abs(at.x - 5.5) < .01, string.format("%.1f, %.1f", at.x, at.y))
  s.sits = true at = {x = 1, y = 1, z = 0} park() T.till(5000, function() return done ~= nil end) T.ok("you sit in it already: left alone", done == true and at.x == 1, "x " .. at.x)
end)

T.case("room for the car, and along the road", function()      -- your own road: it runs north along x = 0, places are 5 m east of it
  begin()
  local YOU, cars, made, deleted, skew = 900001, {}, {}, 0, 0
  local you = {x = -8, y = 0, z = 0}
  local answer = {["PLAYER::PLAYER_PED_ID"] = function() return YOU end, ["ENTITY::DOES_ENTITY_EXIST"] = function(e) return e == YOU or cars[e] ~= nil end, ["ENTITY::IS_ENTITY_DEAD"] = function() return false end,
    ["ENTITY::GET_ENTITY_COORDS"] = function(e) local p = e == YOU and you or cars[e] return {x = p.x, y = p.y, z = p.z} end, ["ENTITY::GET_ENTITY_SPEED"] = function() return 0.0 end, ["VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS"] = function() return 3 end,
    ["ENTITY::GET_ENTITY_HEADING"] = function(e) return cars[e] and cars[e].h or 0.0 end, ["ENTITY::SET_ENTITY_HEADING"] = function(e, h) cars[e].h = h + math.rad(skew(cars[e])) end, ["ENTITY::SET_ENTITY_COORDS"] = function(e, p) local c = cars[e] c.x, c.y, c.z = p.x, p.y, p.z end,
    ["ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY"] = function() return true end, ["PATHFIND::IS_POINT_ON_ROAD"] = function() return false end, ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return 0 end, ["VEHICLE::IS_VEHICLE_STOLEN"] = function() return true end, ["MISC::IS_POSITION_OCCUPIED"] = function() return false end}
  local function native(name, ...) if answer[name] then return answer[name](...) end if name:find("^CLOCK::") then return vh.native(name, ...) end end
  for _, from in ipairs({false, "=stand", "=free", "=stage"}) do local was = T.need("n", from or nil) T.set("n", native, from or nil) T.later(function() T.set("n", was, from or nil) end) end
  T.fakeVh("road_near", function(p) return {x = 0, y = p.y, z = 0}, 0 end) T.fakeVh("nearby_people", function() return {} end)
  T.fakeVh("nearby_vehicles", function() local l = {} for e, c in pairs(cars) do if math.sqrt((c.x - you.x) ^ 2 + (c.y - you.y) ^ 2) < 120 then l[#l + 1] = e end end return l end)
  local who = vh.model_key(me()) T.fakeVh("model_key", function() return who end)
  T.fakeVh("find_model", function() return 1 end) T.fakeVh("release", function() return true end) T.fakeVh("delete", function(e) deleted = deleted + 1 cars[e] = nil return true end)
  T.fakeVh("spawn_vehicle", function(_, p, h) made[#made + 1] = 900100 + #made cars[made[#made]] = {x = p.x, y = p.y, z = p.z, h = h} return made[#made] end)
  local function gap(e) local least = 1e9 for k, c in pairs(cars) do if k ~= e then least = math.min(least, math.sqrt((c.x - cars[e].x) ^ 2 + (c.y - cars[e].y) ^ 2)) end end return least end
  local function go(taken)                       -- a bought car; every place from -taken to taken metres along the road is full
    if job() then T.need("endJob")() end
    cars, made, deleted, you, my().sold = {}, {}, 0, {x = -8, y = 0, z = 0}, {} T.purse(20000, 0)
    T.need("buy")({id = "car", seller = 1, trust = 100, price = 4000}) local j = job() if not j then return end
    for i = -taken, taken, 6 do cars[900500 + i] = {x = 5, y = j.at.y + i, z = 0, h = 0} end
    you = {x = -8, y = j.at.y - 70, z = 0} T.mark() return j, j.at.y
  end
  skew = function() return 0 end
  local j, y = go(12) if not T.ok("bought", j ~= nil, T.notices()) then return end
  T.till(6000, function() return #made > 0 end) T.wait(1500)
  T.ok("the place is taken: further along the same road", #made == 1 and gap(made[1]) >= 6 and math.abs(cars[made[1]].y - y) <= 40, #made > 0 and string.format("%.1f m to the next car", gap(made[1])) or "no car")
  T.ok("the marker goes with it", made[1] and math.abs(j.at.y - cars[made[1]].y) < 1 and T.sent("guide_to") >= 1, "")
  j, y = go(60) T.wait(5000) T.ok("no room: they wait with it, and say so once", #made == 0 and job() == j and select(2, T.notices():gsub("as soon as there is room", "")) == 1, T.notices())
  for e, c in pairs(cars) do if c.y > y then cars[e] = nil end end T.ok("room: there it comes", T.till(6000, function() return #made == 1 end) and gap(made[1]) >= 6, #made .. " cars")
  j = go(60) T.wait(3000) local before = vh.cash() j.till = 0 T.till(9000, function() return job() == nil and vh.cash() > before end) T.wait(300)
  T.ok("never any room until the time is over: your money comes back", job() == nil and vh.cash() == 20000 and my().sold.car == nil and T.told("no room for the car"), "$" .. vh.cash())
  local at skew = function(c) at = at or c.y return math.abs(c.y - at) < 1 and 13 or 0 end      -- ground that turns every car by 13 degrees, just there
  j = go(-1) T.till(6000, function() return #made > 0 end) T.wait(6000)
  T.ok("13 degrees askew each time at that place: another one, parallel", #made == 1 and math.abs(math.deg(cars[made[1]].h)) <= 5 and math.abs(cars[made[1]].y - at) >= 8, made[1] and string.format("%.1f degrees", math.deg(cars[made[1]].h)) or "no car")
  T.ok("and the marker is there", made[1] and math.abs(j.at.y - cars[made[1]].y) < 1, "")
  if job() == j and not j.trap then
    answer["PED::GET_VEHICLE_PED_IS_USING"] = function() return made[1] end you = {x = cars[made[1]].x, y = cars[made[1]].y, z = 0} T.mark()
    T.ok("you sit in it: yours", T.till(6000, function() return job() == nil end), T.notices()) local k, v = T.sent("car_bought")
    T.ok("whoever keeps your cars hears where it stands, and that nobody asks for papers", k == 1 and v.stolen == true and v.trade == true and v.at and math.abs(v.at.y - you.y) < 1 and v.t ~= nil, k .. " times")
  end
end)
-- The real one, on a real road beside you. Outside the game there is no road, so only the game can answer. Measured against the road it is put
-- beside (R): at the mouth of a side road the nearest road is that one, and a car that stood right counted as 97 degrees askew (2026-12-25).
T.case("a real car beside a real road", function()
  local stand, free = T.need("stand"), T.need("free") local S = T.need("S", "=stand") local here = S.me() and S.pos(S.me()) local road, degrees if here then road, degrees = vh.road_near(here) end
  if not road or S.far(road, here) > 100 then return T.skip("a real car beside a real road", "no road near you") end
  local p, r, q, taken = free.near(road, math.rad(degrees or 0), 5, 60, true) if not p then return T.skip("a real car beside a real road", taken) end
  local e, done, crowded local key = vh.find_model("stanier") vh.after(0, function() e = key and vh.spawn_vehicle(key, {x = p.x, y = p.y, z = p.z + .5}, r) or false end) T.till(6000, function() return e ~= nil end)
  if not e then return T.skip("a real car beside a real road", "SETTINGS > Labs > experimental spawning is off") end
  T.later(function() if S.there(e) then vh.delete(e) end end) stand(e, q, r, function(ok, c) done, crowded = ok, c end, free) T.till(20000, function() return done ~= nil end)
  local off = math.abs(math.deg((vh.native("ENTITY::GET_ENTITY_HEADING", e) - r + math.pi) % (2 * math.pi) - math.pi))
  T.game("a real car: parallel to the road", done == true and (off <= 6 or off >= 174), string.format("%.1f degrees", off)) T.game("a real car: not on or in another one", not crowded and not free.under(e), "") T.shot("a car beside the road")
end)

T.case("what a big job and the dog bring", function()
  begin() clock(12) luck(50) local M = more()
  local function bring(id, value, what) T.mark() T.emit("loot", {id = id, what = what or "the crates", value = value, from = "big-jobs"}) T.wait(120) return T.sent("loot_taken") end
  local n, answer = bring("job1", 28000) T.ok("taken, and answered at once", n == 1 and answer.id == "job1" and #my().loot == 1 and my().heat == 10, n .. " answers, heat " .. my().heat)
  n, answer = bring("job1", 28000) T.ok("the same id again: answered, kept once", n == 1 and answer.id == "job1" and #my().loot == 1 and my().heat == 10, #my().loot .. " things")
  n = bring("job2", 9000) T.ok("a second large thing: no room, no answer", n == 0 and #my().loot == 1, n .. " answers")
  n = bring("pet1", 400, "a sealed packet") T.ok("a small one still fits", n == 1 and #my().loot == 2, #my().loot .. " things")
  my().heat = 85 n = bring("pet2", 400) T.ok("too much heat: not wanted, no answer", n == 0 and #my().loot == 2, n .. " answers") my().heat = 0
  T.toggle("They keep what others bring", false) n = bring("pet3", 400) T.ok("switched off: no answer", n == 0 and #my().loot == 2, n .. " answers") T.toggle("They keep what others bring", true)
  bring(nil, 400) bring("x", -5) T.emit("loot", "x") T.wait(60) T.ok("nonsense does nothing", #my().loot == 2, #my().loot .. " things")
  -- the small one, at once
  T.purse(0, 0) local page = T.phone("market", "loot:pet1") T.ok("its page: at once or to a buyer", page[1].text == "A sealed packet" and page[3].text == "At once, $340" and page[4].text == "To a buyer, $440", page[3].text .. ", " .. page[4].text) T.shot("kept for you")
  T.mark() page[3].on() T.till(12000, function() return vh.cash() >= 340 end) local k, i = T.sent("income") T.ok("sold and told as dirty money", vh.cash() == 340 and k == 1 and i.sum == 340 and i.kind == "dirty" and #my().loot == 1, "$" .. vh.cash())
  -- the large one, to a buyer by the road
  my().heat = 0 M.view("loot:job1")[4].on() T.ok("a buyer waits: nothing paid yet", job() ~= nil and job().kind == "loot" and job().cost == 30800, "$" .. (job() and job().cost or 0)) if not job() then return end
  T.ok("not sold twice meanwhile", M.view("loot:job1")[3].why ~= nil, tostring(M.view("loot:job1")[3].why))
  local function near(d) s.at = {x = job().at.x + d, y = job().at.y, z = 0} run() end
  job().trap = true near(40) near(160) T.ok("a trap, seen in time: turned back, still yours", job() == nil and #my().loot == 1 and s.raised == nil, #my().loot .. " things")
  M.view("loot:job1")[4].on() job().trap = true near(40) near(2) T.mark() T.answer("use") T.wait(1300) T.ok("walked into it: one star, and it is still yours", job() == nil and s.raised == 1 and #my().loot == 1 and vh.cash() == 340 and T.sent("offence") == 1, "$" .. vh.cash()) s.raised, my().heat = nil, 0
  T.set("nextPay", 0) T.purse(0, 0) my().owed = 0 M.view("loot:job1")[4].on() job().trap = false near(40) near(2) T.mark() T.answer("use") T.wait(200) T.ok("handed over", job() == nil and #my().loot == 0 and my().owed + vh.cash() == 30800, "$" .. my().owed + vh.cash())
  T.till(30000, function() return vh.cash() >= 10000 end) k, i = T.sent("income") T.ok("paid in parts of $5,000, each told when it is there", vh.cash() >= 10000 and k == vh.cash() // 5000 and i.sum == 5000 and i.kind == "dirty", "$" .. vh.cash() .. ", told " .. k .. " times")
  my().owed, my().untold = 0, 0
end)
T.case("paid and under way when the game saved: after the load the money is back, once", function()
  begin() my().owed = 0 T.purse(1000, 0) local o = plain("pistol") T.need("buy")(o)
  local kept = vh.json.decode(vh.json.encode(my())) T.ok("paid, and it stands in the store", vh.cash() == 500 and kept.under and kept.under.price == 500, "$" .. vh.cash())
  T.set("job", nil) T.set("who", nil) T.need("load")(me())       -- as after a start: nothing runs, and the store speaks
  T.ok("owed to you, and to be had again", my().owed == 500 and not my().sold.pistol and my().under == nil, tostring(my().owed))
  T.set("nextPay", 0) T.till(12000, function() return vh.cash() == 1000 end) T.ok("and paid", vh.cash() == 1000 and my().owed == 0, "$" .. vh.cash())
  T.need("save")() T.set("who", nil) T.need("load")(me()) T.set("nextPay", 0) T.wait(4500) T.ok("not a second time", vh.cash() == 1000 and my().owed == 0, "$" .. vh.cash())
end)
T.case("roads are known only near you", function()
  begin() T.set("spots", {}) local here = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true) T.fakeVh("road_near", function(p) if (p.x - here.x) ^ 2 + (p.y - here.y) ^ 2 > 420 ^ 2 then return nil end return {x = p.x, y = p.y, z = 0}, 90 end)
  local spot, none = T.need("spot"), 0 for _ = 1, 400 do if not spot(6) then none = none + 1 end end T.ok("there is always a place for a parcel", none == 0, none .. " of 400 without one")
end)

-- ---------------------------------------------------------------- the ways money goes that nobody had looked at
local function host() return T.need("_ENV").vh end
T.case("another character while a parcel is under way: the money waits for the one who paid", function()
  begin() T.purse(1000, 0) local mine = vh.model_key(me()) local body = mine
  T.fakeVh("model_key", function() return body end) T.later(function() host().store.set("who_" .. string.format("%X", mine + 1), nil) end)
  T.need("buy")(plain("pistol")) if not T.ok("paid", vh.cash() == 500 and job() ~= nil, "$" .. vh.cash()) then return end
  body = mine + 1 T.mark() T.emit("player_spawned", {}) T.wait(100) run()
  T.ok("called off, and nothing goes into the other one's wallet", job() == nil and vh.cash() == 500 and T.sent("untaxed") == 0, "$" .. vh.cash())
  T.set("nextPay", 0) T.wait(4500) T.ok("not later either: the other one is owed nothing", vh.cash() == 500 and my().owed == 0, "$" .. vh.cash())
  body = mine T.set("nextPay", 0) run() T.till(12000, function() return vh.cash() == 1000 end)
  local n, u = T.sent("untaxed") T.ok("the one who paid is back: there it is, told as money back when it came", vh.cash() == 1000 and my().owed == 0 and n == 1 and u.amount == 500, "$" .. vh.cash() .. ", told " .. n .. " times")
end)
T.case("a payment the game takes and then does not book is owed again", function()
  begin() my().owed = 0 T.purse(0, 0)
  T.emit("ledger_new", {id = 1, mod = "backroom", pot = "wallet", sum = -700, why = "did not go through"}) T.wait(60)
  T.ok("what did not arrive is owed to you again", my().owed == 700, "$" .. my().owed)
  T.emit("ledger_new", {id = 2, mod = "casino", pot = "wallet", sum = -700, why = "did not go through"}) T.emit("ledger_new", {id = 3, mod = "backroom", pot = "wallet", sum = 500, why = "did not go through"})
  T.emit("ledger_new", {id = 4, mod = "backroom", pot = "wallet", sum = -300, why = "a buyer pays"}) T.emit("ledger_new", "x") T.wait(60)
  T.ok("another part's, a purchase, an ordinary booking: none of ours", my().owed == 700 or my().owed + vh.cash() == 700, "$" .. my().owed)
  T.set("nextPay", 0) T.till(12000, function() return vh.cash() == 700 end) T.ok("and it is tried again", vh.cash() == 700 and my().owed == 0, "$" .. vh.cash())
end)
T.case("a meeting: what you talked them down to stays", function()
  begin() clock(23) luck(10) meet(false) if not T.ok("at night, for somebody they know: 15 % less", job() ~= nil and job().cost == 430, T.notices()) then return end
  near(40) near(2) T.answer("use") T.wait(60) T.answer("walk") T.wait(300) T.ok("a quarter less, or I walk", job().cost == 320, "$" .. job().cost)
  luck(99) T.answer("less") T.wait(300) T.ok("they say no to 10 % less: the quarter stays off", job().cost == 320, "$" .. job().cost)
  luck(10) T.answer("less") T.wait(300) T.ok("they say yes: a tenth less of what it was by then", job().cost == 290, "$" .. job().cost)
  T.answer("pay") T.wait(100) T.ok("and that is what is paid", vh.cash() == 20000 - 290 and s.guns == 1, "$" .. vh.cash())
end)
T.case("a debt does not grow while a mission or a cell holds you", function()
  begin() clock(12) luck(50) local M = more() M.hist(1).deals = 2 T.fakeVh("paused", function() return false end)
  M.lend(plain("pistol")) run() T.ok("on credit: $580, due in a day", my().credit.sum == 580 and my().credit.due - T.need("minute")() == 1440, "$" .. my().credit.sum)
  s.mission = true run() s.date, s.hour = 11, 15 run() T.ok("a mission that takes more than a day: not late", my().credit.late == 0 and my().credit.sum == 580 and M.hist(1).late == 0, "$" .. my().credit.sum .. ", late " .. my().credit.late)
  s.mission = false T.mark() run() T.ok("after it you have the time you had", my().credit.late == 0 and my().credit.due - T.need("minute")() == 1440 and not T.told("You are late"), my().credit.due - T.need("minute")() .. " minutes")
  T.emit("custody", {on = true}) T.wait(60) run() s.date, s.hour = 13, 9 run() T.emit("custody", {on = false}) T.wait(60) run()
  T.ok("the same in a cell", my().credit.late == 0 and my().credit.sum == 580 and my().credit.due - T.need("minute")() == 1440, "$" .. my().credit.sum .. ", late " .. my().credit.late)
  s.date, s.hour = 14, 10 run() run() T.ok("outside the clock runs: late, a quarter on top", my().credit.late == 1 and my().credit.sum == 730, "$" .. my().credit.sum)
  s.date = 40 run() run() T.ok("a long time away: one step more, not one for each day", my().credit.late == 2 and my().credit.sum == 910, "$" .. my().credit.sum)
  s.date = 3 run() T.ok("a clock that went back: nothing more, and a day to pay", my().credit.sum == 910 and my().credit.due - T.need("minute")() <= 2 * 1440, "$" .. my().credit.sum) my().credit = nil
end)
T.case("called off by yourself with a debt for it: said so", function()
  begin() clock(12) luck(50) local M = more() M.hist(1).deals = 2 T.purse(0, 0)
  T.need("buy")(plain("pistol"), "credit") if not T.ok("on credit", job() ~= nil and my().credit ~= nil, T.notices()) then return end
  local p = T.phone("market", "job") T.ok("the page says what it costs you", tostring(p[3].confirm):find("You still owe", 1, true) ~= nil, tostring(p[3].confirm))
  T.mark() T.need("drop")() T.ok("called off: the debt stays, and you are told", job() == nil and my().credit ~= nil and T.told("You still owe the money"), T.notices()) my().credit = nil
end)
T.case("the minutes of play are not written every twenty seconds", function()
  begin() T.fakeVh("paused", function() return false end) local count, real = 0, host().store.set
  host().store.set = function(k, v) if k == "lived" then count = count + 1 end return real(k, v) end T.later(function() host().store.set = real end)
  T.set("lived", 0) T.wait(61000)
  T.ok("a minute of play is counted", T.need("lived") >= 40 and T.need("lived") <= 80, T.need("lived") .. " s")
  T.ok("and reaches the store once a minute, not three times", count <= 2, count .. " writes")
end)
-- Since 2026-12-26 the menu says why a mod ends and why there is a new body.
T.case("a load in the middle of a job: that save says itself what you have", function()
  for _, why in ipairs({"load", "undo", "fresh", "off"}) do
    begin() T.purse(1000, 0) T.need("buy")(plain("pistol")) if not T.ok("paid", vh.cash() == 500 and job() ~= nil, "$" .. vh.cash()) then return end
    T.mark() T.need("ended")(why) T.till(3000, function() return vh.cash() == 1000 end)
    if why == "off" then T.ok("switched off: your $500 come back", vh.cash() == 1000 and job() == nil and T.sent("untaxed") == 1, "$" .. vh.cash())
    else T.ok(why .. ": nothing is paid into that save, nothing said", vh.cash() == 500 and job() == nil and T.sent("untaxed") == 0 and not T.told("come back"), "$" .. vh.cash() .. "; " .. T.notices()) end
  end
  begin() T.purse(1000, 0) local mine = vh.model_key(me()) local body = mine
  T.fakeVh("model_key", function() return body end) T.later(function() host().store.set("who_" .. string.format("%X", mine + 1), nil) end)
  T.need("buy")(plain("pistol")) local paid, first = vh.cash(), my()
  body = mine + 1 T.mark() T.emit("player_spawned", {why = "load"}) T.wait(100)
  T.ok("a save of the other character is a load, not a switch: nothing waits for the first one", paid == 500 and job() == nil and first.owed == 0, "$" .. first.owed .. " owed")
end)
-- the last one: it switches the part off and on
T.case("switched off: the minutes of play are kept", function()
  begin() T.set("lived", 1380)
  -- L3-60: handed to the fence, and the part ends before the bag is looked at: the thing was gone and the money never came
  local bag, key = {[1001] = 1}, "backroom.who_" .. T.need("who")
  T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", 7) T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", function(_, id) return bag[id] or 0 end)
  T.fakeVh("take_item", function(id) bag[id] = bag[id] - 1 return true, "ok" end) T.toggle("A fence for things in your bag", true) clock(12)
  local owed = my().owed more().fence({id = 1001, name = "A watch", pay = 70})
  T.ok("handed over, nothing paid yet", bag[1001] == 0 and my().owed == owed, my().owed)
  local cash = vh.cash() T.part("backroom", false)
  T.ok("the part ends in that moment: what the fence pays is owed to you, in the store, and nothing is booked at an end that may be a load", vh.store.get(key).owed == owed + 70 and vh.cash() == cash, tostring(vh.store.get(key).owed))
  T.ok("the end of the part writes them", vh.store.get("backroom.lived") == 1380, tostring(vh.store.get("backroom.lived"))) T.part("backroom", true) T.till(4000, function() return T.get("my") ~= nil end)
  T.ok("they are there again", T.need("lived") >= 1380 and T.need("lived") < 2400, tostring(T.need("lived")))
  T.till(12000, function() return vh.cash() == cash + 70 end)
  T.ok("on again: the fence's money comes, once", vh.cash() == cash + 70 and vh.store.get(key).owed == owed, vh.cash() - cash)
end)
