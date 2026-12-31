-- Test of Car dealers (docs/mod-tests.md): the rules by numbers, the desk and the talks with a stand-in for Market, so nothing is spawned and
-- no money moves. A whole purchase together with the real Market, instalments, loads and forty days: tests/land_test.lua.
local H = T.need("H")
local P, D, A, K, F, S = H.folk, H.deal, H.after, H.desk, H.floor, H.S
local SHOP = {{"asterope2", "Asterope GZ", "every", 120, 26000, 22000}, {"sultan", "Sultan", "every", 140, 36000, 30500}, {"granger", "Granger", "suv", 118, 52000, 44000}, {"toros", "Toros", "suv", 150, 98000, 83000}, {"bison", "Bison", "pickup", 110, 36000, 30000},
  {"speedo", "Speedo", "van", 95, 26000, 22000}, {"dominator", "Dominator", "muscle", 140, 48000, 41000}, {"akane", "Akane", "every", 125, 28000, 23500}, {"enduro", "Enduro", "bike", 90, 7000, 6000}, {"astron", "Astron", "suv", 135, 60000, 51000}}
local TERMS = {down = 0.2, loan = {{days = 5, share = 0.03}, {days = 10, share = 0.06}, {days = 20, share = 0.12}}, lease = {{days = 10, share = 0.06}, {days = 20, share = 0.12}}, leaseDown = 0.1, leaseRest = 0.45, least = 3000}
local w
local function clear(t) for k in pairs(t) do t[k] = nil end end
local function market(cars, more)                -- what Market tells
  local v = {from = "market", cars = cars or w.cars, shop = SHOP, terms = TERMS, busy = false}
  for k, x in pairs(more or {}) do v[k] = x end
  T.emit("garage", v) T.wait(60)
end
local function begin()
  w = {day = 5000, hour = 12, cars = {}, at = {x = 100000.0, y = 0.0, z = 5.0}}
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.hour end) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", 12)
  local day = S.day S.day = function() return w.day end T.later(function() S.day = day end)
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return w.at end) T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return nil end)
  T.fakeVh("mission", function() return false end) T.fakeVh("paused", function() return false end) T.fakeVh("spawn_ped", function() return nil end)
  T.fakeVh("nearby_people", function() return {} end) T.fakeVh("road_near", function(p) return {x = p.x, y = p.y - 20, z = 5.0}, 0 end) T.fakeVh("units", function() return "metric" end)
  T.keep(H.cfg) H.cfg.people, H.cfg.hours, H.cfg.trouble, H.cfg.rudy = true, true, true, true
  H.locked = nil
  local my = H.my()
  local function empty() clear(my.mem) clear(my.deals) clear(my.owed) my.last, my.rudy, my.seen = nil, nil, nil clear(H.contracts) clear(H.sold) A.receiptRead() T.set("show", nil, "=floor") T.set("licence", nil, "=floor") clear(T.need("places", "=floor")) F.leave() end
  empty() T.later(empty)
  T.set("lastDay", w.day)
  T.purse(100000, 1000000)
  market() T.mark()
end
local function item(path, text, screen) for _, i in ipairs(K.view(path, screen == true)) do if type(i) == "table" and i.text and i.text:find(text, 1, true) then return i end end end
local karin, rudy, fisher = P.BY.karin, P.RUDY, P.BY.fisher
local function some(h, kind) for _, o in ipairs(H.stock(h)) do if not kind or o.kind == kind then return H.dealOf(h, o.id), o end end end

T.case("ten houses, and prices nobody gets rich with", function()
  begin()
  local bad = {}
  for _, h in ipairs(P.HOUSES) do
    if not P.temper(h) or #h.sells == 0 or #h.hello < 10 then bad[#bad + 1] = h.id end
    for _, o in ipairs({"yes", "no", "last", "gone"}) do if not P.price(h, o) then bad[#bad + 1] = h.id .. " " .. o end end
  end
  T.ok("each with somebody who has something to say", #P.HOUSES == 10 and #bad == 0, table.concat(bad, ", "))
  local a, b = D.stock(karin, SHOP, 700), D.stock(karin, SHOP, 700)
  local same = #a > 0 and #a == #b
  for i in ipairs(a) do same = same and a[i].id == b[i].id and a[i].price == b[i].price end
  T.ok("the same cars on the same day, so a load changes nothing", same, #a .. " cars")
  T.ok("others in the next week", D.stock(karin, SHOP, 700)[1].id ~= D.stock(karin, SHOP, 707)[1].id, "")
  local low, hidden, n = 1e9, 0, 0
  for day = 1, 300, 3 do
    for _, h in ipairs({karin, P.BY.westview, rudy}) do
      for _, o in ipairs(D.stock(h, SHOP, day)) do
        local best = o.price * (1 - 0.45 * (h.yard and 1 or 0) - (h.yard and 0 or 0.17)) * 0.955
        if o.kind == "new" then low = math.min(low, best / (o.worth * 0.76)) end
        n, hidden = n + 1, hidden + #o.hidden
        if o.kind ~= "yard" and #o.hidden > 0 then low = 0 end
      end
    end
  end
  T.ok("a new car at the best price is still dearer than what a dealer pays for it", low > 1, string.format("%.2f", low))
  T.ok("only Rudy keeps quiet about something", hidden > 0, hidden .. " of " .. n)
end)

T.case("bargaining: tempers, odds, and no second try after a load", function()
  begin()
  local deal = some(karin, "new")
  local list = deal.o.price
  local copy = {ref = deal.ref, o = deal.o, known = {}, extras = {}, asked = 0, less = 0}
  local first, again = D.bargain(karin, deal, "less"), D.bargain(karin, copy, "less")
  T.ok("the same answer to the same word", first == again and deal.less == copy.less, first .. " / " .. again)
  for _ = 1, 6 do D.bargain(karin, deal, "less") end
  T.ok("four words, then it was the last one", deal.asked <= 4 and D.bargain(karin, deal, "less") == "last", tostring(deal.asked))
  T.ok("never further than they go", D.price(karin, deal) >= list * (1 - D.most(karin, deal)) * 0.99, D.price(karin, deal) .. " of " .. list)
  T.ok("a proud one gives less money and more things", D.most(fisher, {}) < D.most(P.BY.status, {}) and P.temper(fisher).extra == true, "")
  local late = D.most(P.BY.marlin, {}) w.hour = 18
  T.ok("somebody tired goes further in the evening", D.most(P.BY.marlin, {}) > late, "")
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", 28)
  T.ok("and everybody at the end of the month", D.most(karin, {}) > P.temper(karin).most, "")
  P.of(karin).bought = 2
  T.ok("a price for regulars", D.price(karin, {o = {price = 100000}}) == 97000, tostring(D.price(karin, {o = {price = 100000}})))
  local extra = some(karin, "new")
  T.ok("something thrown in, twice at most", D.extra(karin, extra) and D.extra(karin, extra) and D.extra(karin, extra) == nil and #extra.extras == 2, #extra.extras .. "")
end)

T.case("your old car, and how you pay", function()
  begin()
  local row = {id = 7, name = "Bison", swap = 9000, worth = 12000}
  T.near("a warm one takes it for a little more", D.swapOff(karin, row, 40000), 9360, 0)
  T.ok("not a leased one", select(2, D.swapOff(karin, {swap = 9000, why = "It is leased"}, 40000)) == "It is leased", "")
  T.ok("nor one worth more than the new one", D.swapOff(karin, row, 9000) == 0, "")
  local deal = {o = {price = 40000}, how = "loan", days = 10, swap = {off = 9000}}
  local s = D.sum(karin, deal, TERMS)
  T.ok("the sums of the bank", s.now == 6200 and s.each == math.ceil(24800 * 1.06 / 10) and s.total == s.now + 10 * s.each, s.now .. ", " .. s.each)
  local l = D.sum(karin, {o = {price = 40000}, how = "lease", days = 10}, TERMS)
  T.ok("a lease costs less a day and leaves a rest", l.each < s.each and l.keep == 18000 and l.now == 4000, l.each .. ", " .. l.keep)
  local best, words = D.advise(karin, H.stock(karin), D.USES[2], 60000)
  T.ok("advice within the budget", best and best.price <= 60000 and words:find(best.name, 1, true), words)
  T.ok("and an honest no", D.advise(karin, H.stock(karin), D.USES[2], 100) == nil, "")
end)

T.case("the desk: signed once, a contract, and a failure that costs nothing", function()
  begin()
  local deal, o = some(karin, "new")
  local id = o.id
  local p = K.view("c:" .. id, true)
  T.ok("one car with a picture, bars and a contract", p[1].picture == o.model and #p[1].bars == 5 and p.basket.total == D.price(karin, deal), H.money(p.basket.total))
  T.ok("on the phone there is no bargaining once you know the way", item("c:" .. id, "That is too much").why == nil, "no way known")
  T.need("places", "=floor").karin = {x = 0.0, y = 0.0, z = 0.0}
  T.ok("then it is said face to face", (item("c:" .. id, "That is too much").why or ""):find("face to face"), "")
  item("c:" .. id, "10 instalments", true).on(0) p = K.view("c:" .. id, true) p.basket.pay()
  local n, buy = T.sent("garage_buy")
  T.ok("Market is asked, and nothing is taken here", n == 1 and buy.id == deal.ref and buy.days == 10 and buy.sum == p.basket.total and T.purse() == 100000, n .. "")
  T.ok("not a second time", K.view("c:" .. id, true).basket.why == "The bank is booking your payment", "")
  T.emit("garage_state", {id = deal.ref, state = "failed", why = "Not enough money"}) T.wait(60)
  T.ok("no: it says why and can be signed again", K.view("c:" .. id, true).basket.why == nil and T.told("Not enough money") and #H.contracts == 0, "")
  p = K.view("c:" .. id, true) p.basket.pay()
  T.emit("garage_state", {id = deal.ref, state = "yours", car = 4}) T.wait(60)
  T.emit("garage_state", {id = deal.ref, state = "yours", car = 4}) T.wait(60)
  T.ok("one contract, however often it is told", #H.contracts == 1 and H.contracts[1].till == w.day + 20 and H.contracts[1].plate == w.day + 3, #H.contracts .. "")
  T.ok("a letter, a date and a paper", T.sent("mail") == 1 and T.sent("date_add") >= 1 and T.sent("docs") >= 1, T.effects())
  T.ok("it does not stand there any more", H.my().deals[id] == nil and P.of(karin).bought == 1 and (function() for _, x in ipairs(H.stock(karin)) do if x.id == id then return false end end return true end)(), "")
  T.ok("and a receipt on the screen", A.receipt() and A.receipt().total == p.basket.total, "") A.receipt().on() T.ok("put away", A.receipt() == nil, "")
  -- the answer was lost: the car in the garage tells it
  local other = some(karin, "new") other.signed = vh.ticks()
  market({{id = 9, ref = other.ref, model = other.o.model, name = other.o.name, state = 100, miles = 0, faults = {}, worth = 1, swap = 1, km = 0, crashes = 0, services = 0}})
  T.ok("a car with our paper and no contract gets one", #H.contracts == 2 and H.contracts[2].car == 9, #H.contracts .. "")
  T.emit("garage_gone", {id = 9, ref = other.ref, why = "sold"}) T.wait(60) T.ok("sold: it is not on your list any more", #A.mine() == 1, #A.mine() .. "")
  market({{id = 9, ref = other.ref, model = other.o.model, name = other.o.name, state = 100, miles = 0, faults = {}, worth = 1, swap = 1, km = 0, crashes = 0, services = 0}}) T.ok("the sale undone by an older save: there again", #A.mine() == 2, #A.mine() .. "")
  T.emit("garage_gone", {id = 9, ref = other.ref, why = "undone"}) T.wait(60)
  T.ok("an older save: neither car nor contract", #H.contracts == 1 and P.of(karin).bought == 1, "")
end)

T.case("a recall, a warranty, a missed service", function()
  begin()
  local deal = some(karin, "new")
  local c = D.contract(karin, deal, 4, w.day, D.sum(karin, deal, TERMS)) c.who, c.recall = H.who(), {day = w.day + 4, fault = "tank"}
  H.contracts[1] = c
  local row = {id = 4, ref = c.ref, model = c.model, name = c.name, state = 90, miles = 100, faults = {}, worth = 1, swap = 1, km = 0, crashes = 0, services = 0}
  w.cars = {row}
  w.day = w.day + 4 A.newDay(w.day) market()
  T.ok("a letter: it has to come back", T.told("") and c.recall.told == w.day and T.sent("mail") >= 1 and item("k:" .. c.ref, "recall done") ~= nil, "")
  T.mark() item("k:" .. c.ref, "recall done").on(0)
  local n, v = T.sent("garage_do")
  T.ok("done for nothing", n == 1 and v.act == "fix" and v.fault == "tank" and c.recall.done == "yes" and T.purse() == 100000, "")
  c.recall = {day = w.day - 20, told = w.day - 12, fault = "gears"} T.mark()
  local dice = D.dice D.dice = function() return function() return 0.1 end end w.day = w.day + 1 A.newDay(w.day) market() D.dice = dice
  n, v = T.sent("garage_do") T.ok("whoever does not care may have it on the road", n == 1 and v.act == "fault" and v.fault == "gears" and c.recall.done == "late", n .. "")
  row.faults = {{id = "gears", text = "The gearbox slips"}} market()
  T.mark() item("k:" .. c.ref, "gearbox").on(0) n, v = T.sent("garage_do") T.ok("the warranty pays", n == 1 and v.act == "fix", "")
  row.km = 170 market() T.ok("not with a missed service", (item("k:" .. c.ref, "gearbox").why or ""):find("service is missing"), tostring(item("k:" .. c.ref, "gearbox").why))
  c.first = true T.ok("unless the first repair is on them", item("k:" .. c.ref, "gearbox").why == nil, "") c.first = nil
  row.services = 2 w.day = c.till + 1 market() T.ok("nor after its time", (item("k:" .. c.ref, "gearbox").why or ""):find("run out"), "")
  local breaks, clean = 0, 0
  for day = 1, 2000 do if D.trouble({ref = "x", kind = "new", day = 0}, {faults = {}, km = 0, services = 0, crashes = 0}, day) then clean = clean + 1 end if D.trouble({ref = "x", kind = "new", day = 0}, {faults = {}, km = 400, services = 0, crashes = 4}, day) then breaks = breaks + 1 end end
  T.ok("who does not look after it has more trouble", clean > 10 and clean < 90 and breaks > clean * 2, clean .. " and " .. breaks .. " in 2,000 days")
end)

T.case("Rudy", function()
  begin()
  w.day = w.day + 1 F.write() T.ok("not before the second day", H.my().rudy == nil, "") w.day = w.day + 1 F.write()
  T.ok("then he writes, once", H.my().rudy ~= nil and T.sent("mail") == 1 and (F.write() or T.sent("mail") == 1) and item("", "Rudy's back yard") ~= nil, "")
  local deal for d = 0, 60, 3 do w.day = 6000 + d for _, o in ipairs(H.stock(rudy)) do if #o.hidden > 0 and not deal then deal = H.dealOf(rudy, o.id) end end if deal then break end end
  T.ok("something he keeps to himself", deal ~= nil and #deal.o.hidden > 0, "")
  local price = D.price(rudy, deal)
  T.ok("Ines finds all of it", F.expert(deal) == nil and T.purse() == 99880 and (function() local n = 0 for _ in pairs(deal.known) do n = n + 1 end return n end)() == #deal.o.hidden, "$" .. T.purse())
  T.ok("which gives you something to say", D.odds(rudy, deal, "less") >= 60 and D.most(rudy, deal) > P.temper(rudy).most + 0.03, D.odds(rudy, deal, "less") .. " in 100")
  T.ok("only cash, no old car", item("c:" .. deal.o.id, "10 instalments").why == "He takes cash and nothing else" and item("c:" .. deal.o.id, "Give one").why ~= nil, "")
  item("c:" .. deal.o.id, "in writing").on(0) T.ok("in writing it costs a little more", D.price(rudy, deal) > price, "")
  local c = D.contract(rudy, deal, 5, w.day, D.sum(rudy, deal, TERMS)) c.who = H.who() H.contracts[1] = c
  T.ok("no warranty", c.till == nil and c.written == true and c.recall == nil, "")
  T.mark() T.emit("garage_found", {id = 5, ref = c.ref, name = c.name, fault = "engine", text = "The engine is tired", cost = 2000}) T.wait(60)
  T.ok("what was hidden comes out", c.found and c.found[1].cost == 2000 and T.sent("mail") == 1, "")
  local dice = D.dice D.dice = function() return function() return 0.1 end end A.ring(c, c.found[1]) D.dice = dice
  T.ok("he pays half", c.found[1].paid == 1000 and #H.my().owed == 1, "") T.set("nextGive", 0, "=after") A.tick(vh.ticks())
  T.ok("and it arrives once", T.purse() == 100880 and #H.my().owed == 0, "$" .. T.purse()) A.tick(vh.ticks() + 60000) T.ok("once", T.purse() == 100880, "")
  A.court(c, c.found[1]) local n, v = T.sent("claim") T.ok("the rest goes to court, with a paper", n == 1 and v.sum == 1000 and v.proof == 2 and v.mine == true, n .. "")
end)

T.case("somebody in front of the house, and a dent", function()
  begin()
  w.at = {x = 0.0, y = 0.0, z = 5.0}
  T.emit("place_found", {["for"] = H.ID, list = {{name = "Karin Dealership", x = 10.0, y = 0.0, ground = 5.0}}}) T.wait(1300)
  T.ok("nobody can be made: a key at the place", T.need("at", "=floor") and T.need("at", "=floor").prompt ~= nil, "")
  T.answer("use") T.wait(500)
  local p = T.panel() T.ok("Mei Tanaka says hello", p and p.name == "Mei Tanaka" and p.text == karin.hello, p and p.text)
  T.answer("advice") T.wait(500) T.answer("1") T.wait(500) T.answer("3") T.wait(500)
  p = T.panel() T.ok("and has advice", p and #p.options >= 5 and H.my().last ~= nil, p and p.text)
  T.emit("licence", {kinds = {car = "suspended"}}) T.wait(60)
  T.ok("no drive without a licence", F.showWhy() == "They want to see a driving licence first", "") T.emit("licence", {kinds = {car = "valid"}}) T.wait(60)
  T.answer("show") T.wait(700)
  local n, v = T.sent("garage_show") T.ok("a car is asked for", n == 1 and v.seller == "Mei Tanaka", n .. "")
  local id = v and v.id
  T.emit("garage_view", {id = id, what = "here"}) T.emit("garage_view", {id = id, what = "driven"}) T.emit("garage_view", {id = id, what = "back", lost = 20}) T.wait(60) T.till(3000, function() return T.panel() ~= nil and T.panel().text:find("dented") ~= nil end)
  p = T.panel() T.ok("she has seen the dent", p and p.text:find("dented") ~= nil, p and p.text)
  local before = T.purse() T.answer("pay") T.wait(600)
  T.ok("paid, and forgiven", T.purse() < before and P.of(karin).like == 0, "$" .. before - T.purse())
  T.answer("bye") T.emit("garage_view", {id = id, what = "over", why = "kept"}) T.wait(60)
  T.ok("driving off is an offence, and she remembers", T.sent("offence") == 1 and P.of(karin).cold == w.day + 10, "")
  T.ok("she does not talk business for ten days", #K.view("h:karin") == 1, "")
  w.at = {x = 500.0, y = 0.0, z = 5.0} T.wait(1200) T.ok("gone when you go", T.need("at", "=floor") == nil, "")
end)

T.case("inside, where the doors are open", function()
  begin()
  local I, room, made, spots = H.indoors, 0, {}, {}
  T.keep(H.cfg) H.cfg.inside = true T.later(function() F.leave() I.stop() end)
  T.real("ENTITY::GET_ENTITY_COORDS")            -- begin() says you are 100 km away: there the game makes nobody (2026-12-25)
  local home = vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true)      -- a real one, beside you; where it stands is the test's word
  home = {x = home.x + 3, y = home.y, z = home.z}      -- not in you: the game then makes nobody (2026-12-25)
  T.fakeVh("spawn_ped", function(m, p, h) local e = vh.spawn_ped(m, home, h) if e then made[#made + 1] = e spots[tostring(e)] = {x = p.x, y = p.y, z = p.z + 0.7} T.later(function() vh.delete(e) end) end return e end)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return spots[tostring(e)] or w.at end) T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= nil end)
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() return room end) T.fake("INTERIOR::GET_INTERIOR_AT_COORDS", 5) T.fake("INTERIOR::PIN_INTERIOR_IN_MEMORY", nil) T.fake("INTERIOR::UNPIN_INTERIOR", nil) T.fake("INTERIOR::IS_INTERIOR_READY", true)
  T.fake("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", true) T.fakeVh("doors_near", function() return {{x = 10.0, y = 0.0, z = 5.0}} end) T.fakeVh("world_to_screen", function() end) T.fakeVh("release", function() return true end) T.fakeVh("delete", function() return true end)
  for _, f in ipairs({"ENTITY::SET_ENTITY_VISIBLE", "ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "PED::SET_PED_KEEP_TASK", "TASK::TASK_START_SCENARIO_IN_PLACE_HASH", "TASK::CLEAR_PED_TASKS", "TASK::TASK_WANDER_STANDARD"}) do T.fake(f, nil) end
  w.at = {x = 10.0, y = -30.0, z = 6.0}
  T.emit("place_found", {["for"] = H.ID, list = {{name = "Status Auto Imports", x = 10.0, y = 0.0, ground = 5.0}}}) T.wait(1300)
  -- The game loads somebody first: until then nobody is made (2026-12-25).
  local function stands(n) return T.till(9000, function() local a = T.need("at", "=floor") return a and a.q and #made == n and a.q.ped == made[n] end) end
  stands(1) local at = T.need("at", "=floor") T.ok("Nico stands in front", at and at.q and #made == 1, #made)
  w.at, room = {x = 10.0, y = 4.0, z = 6.0}, 5 T.wait(1500) stands(2)
  T.ok("you go in: he is inside", #made == 2 and at.q and at.q.ped == made[2] and spots[tostring(made[2])].y > 5, #made)
  T.answer("use") T.wait(500) local p = T.panel() T.ok("and talks", p and p.name == "Nico Ferrante", p and p.name) T.answer("bye")
  T.ok("the spot is kept", I.knows("status")) w.at, room = {x = 500.0, y = 0.0, z = 5.0}, 0 T.wait(1300) T.ok("gone when you go", T.need("at", "=floor") == nil)
  H.cfg.inside = false w.at, room = {x = 10.0, y = 4.0, z = 6.0}, 5 T.wait(1500) stands(3) at = T.need("at", "=floor") T.ok("switched off: in front, as before", #made == 3 and at.q and spots[tostring(made[3])].y < 0, #made)
end)

T.case("who stood there has died", function()
  begin()
  local coil = P.BY.coil local was, m = coil.who, P.of(coil) m.bought, m.met = 2, 4
  P.died(coil)
  T.ok("the house is shut, and it is nobody you know", P.shut(coil) and coil.who ~= was and P.of(coil).bought == 0 and P.greet(coil) == coil.hello, coil.who)
  local first = coil.who T.need("places", "=floor").coil = {x = w.at.x, y = w.at.y, z = w.at.z}
  T.wait(1300) T.ok("nobody comes out", T.need("at", "=floor") == nil)
  w.day = w.day + 10 T.wait(1300) T.ok("ten days later somebody else is there", not P.shut(coil) and T.need("at", "=floor") ~= nil and T.need("at", "=floor").house == coil and coil.who == first, coil.who)
  F.leave() P.died(coil) T.ok("that one too: another one again", coil.who ~= first and coil.who ~= was, coil.who)
  local dead = T.need("somebody", "=floor")(karin) dead.gone("time") T.ok("who only goes home comes back", not P.shut(karin)) dead.gone("dead") T.ok("the person in front of the house tells it", P.shut(karin))
  clear(H.my().mem) for _, h in pairs(P.BY) do P.of(h) end T.ok("with another save the old ones are back", coil.who == was and karin.who == "Mei Tanaka", coil.who)
end)

T.case("the other character in the middle of a talk", function()
  begin()
  local key = 0xC1
  T.fakeVh("model_key", function() return key end) T.wait(1200)
  local deal = some(karin)
  T.need("show", "=floor") T.set("show", {house = karin, deal = deal, since = vh.ticks()}, "=floor")
  T.emit("garage_view", {id = deal.ref, what = "back", lost = 20}) T.wait(60) T.till(3000, function() return T.panel() ~= nil and T.panel().text:find("dented") ~= nil end)
  T.ok("the dent is his", T.panel() and T.panel().text:find("dented") ~= nil, T.panel() and T.panel().text)
  local before = T.purse()
  key = 0xC2 T.wait(1300)
  if T.panel() then T.answer("pay") T.wait(600) end
  T.ok("she does not pay for it", T.purse() == before, "$" .. before - T.purse())
  key = 0xC1 T.wait(1200)
  T.later(function() local own = T.need("_ENV").vh own.store.delete("who_C1") own.store.delete("who_C2") end)
end)

-- L6-41: a dent you said nothing to cost nothing, and whoever knew it never paid one.
T.case("a dent, and no answer", function()
  begin() local eco = true T.fakeVh("better", {running = function(id) return eco and id == "economy" end})
  local deal = some(karin)
  T.need("show", "=floor") T.set("show", {house = karin, deal = deal, since = vh.ticks()}, "=floor")
  T.emit("garage_view", {id = deal.ref, what = "back", lost = 20}) T.wait(60) T.till(3000, function() return T.panel() ~= nil and T.panel().text:find("dented") ~= nil end)
  T.ok("she has seen the dent", T.panel() and T.panel().text:find("dented") ~= nil, T.panel() and T.panel().text)
  local before = T.purse() T.mark()
  T.answer(nil, "timeout") T.wait(300)
  local n, v = T.sent("bill")
  T.ok("no word: the bill comes, and nothing is taken from the wallet", n == 1 and v.kind == "damage" and v.amount > 0 and T.purse() == before, n .. " bills, $" .. before - T.purse())
  eco = false T.purse(100) T.mark() T.need("bill", "=floor"){from = "A house", what = "a dent", amount = 400, kind = "damage"} T.wait(60)      -- nobody would ever have charged it
  T.ok("without Economy: what the wallet holds, at once, and no bill nobody charges", T.sent("bill") == 0 and T.purse() == 0 and T.told("$100 paid, the rest is written off"), T.notices())
  T.set("show", nil, "=floor")
end)

T.case("without Market apps", function()
  begin()
  T.set("garageAt", -1e9) T.set("waitingSince", -1e9)      -- its last word is old, and a question has waited for nothing
  T.ok("it says what it needs and sells nothing", H.noMarket() ~= nil and item("", "Market apps") ~= nil and H.sign(karin, {o = {}, ref = "x"}) == H.noMarket(), tostring(H.noMarket()))
end)


-- L6-40: the part goes off while a car stands outside for a drive. The car is Market's, and nobody told it. Last: the part starts anew here.
-- Until 2026-12-26 Market was asked every 25 seconds wherever you were, and built the list of your cars each time.
T.case("Market is asked where its word is needed, not everywhere", function()
  begin()                                         -- far from every dealer
  local function pocket() pcall(T.set, "wantedAt", -1e9) end      -- the phone is put away (the old code has no such note: the case fails there by what it counts)
  T.set("askedAt", vh.ticks()) pocket() T.mark()
  T.wait(61000)
  T.ok("a minute far from every dealer, the phone in the pocket: not asked once", T.sent("garage_ask") == 0, T.sent("garage_ask") .. " times")
  T.ok("its last word still counts: no question waited for nothing", H.garage() ~= nil and H.noMarket() == nil, tostring(H.noMarket()))
  T.mark()
  T.ok("the app Showroom is opened: it shows what Market said last, not that Market is off", item("", "Market apps") == nil)
  T.ok("and Market is asked at once", T.sent("garage_ask") == 1, T.sent("garage_ask") .. " times")
  market() T.mark()
  for _ = 1, 32 do K.view("") T.wait(1000) end    -- the phone asks for the page once a second
  T.ok("while the app is looked at: every 25 seconds", T.sent("garage_ask") == 1, T.sent("garage_ask") .. " times in 32 seconds")
  pocket() market() T.mark()
  H.my().deals.waits = {ref = "waits", house = karin.id, o = {price = 1}, day = w.day, signed = vh.ticks()}
  T.wait(27000)
  T.ok("a signed paper waits for the bank: asked, also far from the house", T.sent("garage_ask") == 1, T.sent("garage_ask") .. " times in 27 seconds")
  H.my().deals.waits = nil
  pocket() T.mark()
  T.wait(15000)
  T.ok("Market did not answer that one, and its word is over 40 seconds old by now: it is off", H.garage() == nil and H.noMarket() ~= nil)
  market() T.mark()
  T.emit("place_found", {["for"] = H.ID, list = {{name = "Karin Dealership", x = 10.0, y = 0.0, ground = 5.0}}}) w.at = {x = 10.0, y = 0.0, z = 5.0} T.wait(1300)
  T.mark() T.wait(26000)
  T.ok("at a dealer: every 8 seconds, as before", F.near() ~= nil and T.sent("garage_ask") >= 2 and T.sent("garage_ask") <= 3, tostring(F.near() and F.near().id) .. ", " .. T.sent("garage_ask") .. " times in 26 seconds")
  w.day = w.day + 1 w.at = {x = 100000.0, y = 0.0, z = 5.0} T.wait(1300) T.mark() T.set("lastDay", w.day - 1) T.wait(1200)
  T.ok("a new day: asked once, for what the day brings", T.sent("garage_ask") == 1, T.sent("garage_ask") .. " times")
end)

T.case("a paper is changed only by a new word of Market", function()
  begin()
  local OLD = {id = 7, model = "sultan", name = "Sultan", worth = 20000, swap = 9000}
  w.cars = {OLD} market()
  local deal, o = some(karin, "new")
  local id = o.id
  deal.swap, deal.how, deal.days = {id = 7, name = "Sultan", off = 9000}, "loan", 10
  local function paper() K.view("c:" .. id, true) return deal.swap ~= nil, deal.how end
  local swap, how = paper()
  T.ok("your old car and ten instalments stand in it", swap and how == "loan", tostring(swap) .. ", " .. tostring(how))
  T.set("garageAt", -1e9) T.set("askedAt", vh.ticks())      -- a load: the page is drawn before Market has answered
  swap, how = paper()
  T.ok("Market has not answered yet: the paper stays as you made it", swap and how == "loan", tostring(swap) .. ", " .. tostring(how))
  w.cars = {} market()
  swap, how = paper()
  T.ok("Market says the car is not yours any more: it goes out of the paper", not swap and how == "loan", tostring(swap) .. ", " .. tostring(how))
end)

T.case("the part goes off in the middle of a drive", function()
  begin()
  local deal = some(karin)
  T.need("show", "=floor") T.set("show", {house = karin, deal = deal, since = vh.ticks()}, "=floor")
  T.mark()
  local function runs() return T.need("running", "@better-life/main.lua")["car-dealer"] ~= nil end
  local function turn(on) T.need("switchPart", "@better-life/main.lua")("car-dealer", on) T.till(2000, function() return runs() == on end) T.wait(200) end
  T.later(function() if not runs() then turn(true) end end)
  local ref = deal.ref
  turn(false)
  local n, v = T.sent("garage_show_end")
  T.ok("Market is told to take the car in", n == 1 and v.id == ref, n .. " told")
  turn(true)
end)
