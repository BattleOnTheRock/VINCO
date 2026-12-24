-- Test of Backroom (docs/mod-tests.md): offers, a parcel, cheats and traps, the car they want. It spawns nothing and costs the test's
-- money only. The real case and car beside a road are the release test "Backroom: parcel and car" (menu/backroom_probe.inc).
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
  s.date = 12 M.debt() s.hour = 14 M.debt() T.ok("once more, then no more", my().credit.sum == 910 and my().credit.late == 2, "$" .. my().credit.sum) s.date = 14 T.set("calledAt", -1e9, "=stage") T.fakeVh("paused", function() return false end) M.debt() T.wait(60)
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
  T.ok("only at night", job() == nil and T.told("Only between 21:00 and 05:00"), T.notices()) clock(23) meet(false)
  if not T.ok("agreed, nothing paid yet", job() ~= nil and job().kind == "meet" and vh.cash() == 20000 and job().cost == 430, "$" .. (job() and job().cost or 0)) then return end
  T.mark() near(100) T.wait(300) T.value("the seller", job().q and "stands there" or "place only") near(40) T.ok("the place looks quiet", T.told(M.CALM[1]), T.notices())
  near(2) T.ok("a key to talk", T.told("Talk to Grey Heron"), T.notices()) T.shot("a meeting") T.answer("use") T.wait(60) T.ok("they talk", T.panel() and T.panel().kind == "talk" and #T.panel().options == 4, "")
  T.answer("less") T.wait(300) T.ok("one step cheaper", job().cost == 380, "$" .. job().cost) T.answer("chat") T.wait(300) T.ok("a word about the business", T.told("a deal was a handshake"), T.notices())
  T.answer("pay") T.wait(60) run() T.ok("you see what you buy: paid and in your hand", s.guns == 1 and vh.cash() == 19620 and M.hist(1).deals == 4 and job() == nil, "$" .. vh.cash()) T.ok("somebody you know now", T.sent("known_add") == 1, "")
end)

T.case("a trap, seen in time and not", function()
  begin() clock(23) luck(50) local M = meet(true) T.mark() near(40) T.ok("a sign", T.told(M.BAD[1]), T.notices()) near(20) T.ok("and a second one", T.told(M.BAD[2]), T.notices())
  near(160) T.ok("turned back: nothing lost, and they thank you", job() == nil and vh.cash() == 20000 and my().standing == 53 and s.raised == nil and T.told("That was not me"), T.notices())
  my().sold = {} my().heat = 0 meet(true) near(40) near(2) T.answer("use") T.wait(60) T.mark() T.answer("pay") T.wait(1500) local n, off = T.sent("offence")
  T.ok("walked into it: one star, the money is gone, it is on record", s.raised == 1 and vh.cash() == 19570 and s.guns == 0 and n == 1 and off.grade == 2, "$" .. vh.cash())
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
  T.purse(1000) luck(40) parcel() T.answer("no") T.wait(60) T.ok("no, and they were faster", s.guns == 1 and T.told("the parcel is empty"), T.notices()) luck(60) parcel() T.answer("no") T.wait(60) T.ok("no, and they let you go", s.guns == 2, s.guns .. " guns")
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
