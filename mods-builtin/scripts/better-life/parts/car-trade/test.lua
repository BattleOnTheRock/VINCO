-- Test of Car trade (docs/mod-tests.md): the ads, a viewing from the first look to the price, repairs, three kinds of buyers, the end of
-- the three days. The place is a few steps from where you really stand, so that car and people are in the picture; where YOU stand is
-- faked, and what a car is told to be. The money is the test's own.
local w
local function my() return T.need("my") end
local function V() return T.get("V", "=yard") end
local function W() return T.get("W", "=yard") end
local function luck(percent) local was = math.random math.random = function(a, b) if not a then return .5 elseif a == 100 and not b then return w.luck or percent end return b and a or 1 end T.later(function() math.random = was end) end
local function item(page, label) for _, it in ipairs(page or {}) do if it.text == label then return it end end end
local function site() T.mark() T.emit("web_ask", {}) T.wait(100) return select(2, T.sent("web_site")) end
local function act(what) T.emit("web_do", {from = "car-trade", id = "cars", act = what}) T.wait(60) end
local function option(id) for _, o in ipairs(T.panel() and T.panel().options or {}) do if o.id == id then return o end end end
local function choose(id) T.answer(id) T.wait(1100) end
local function booked() T.till(20000, function() return not T.need("P").busy() end) T.wait(300) end
local function ad(o)                              -- one we know everything about; the other three stay as the day made them
  local a = {id = "test-1", model = "stanier", state = .8, faults = {}, known = {}, seller = "Ray", checked = {}, asked = 0, note = "Never seen a winter.", price = 9000}
  for k, v in pairs(o or {}) do a[k] = v end
  my().ads[1] = a return a
end
local function car(o)
  local c = {id = "test-c", model = "stanier", state = .8, faults = {}, known = {}, paid = 8000, spent = 0, due = T.need("S").day() + 3}
  for k, v in pairs(o or {}) do c[k] = v end
  my().cars[#my().cars + 1] = c return c
end
local function start(cash, bank)                  -- a stranger at noon on the tenth, 100 m from the place of the next car
  local ped = vh.native("PLAYER::PLAYER_PED_ID")
  local real = vh.native("ENTITY::GET_ENTITY_COORDS", ped, true)
  w = {ped = ped, real = real, at = {x = real.x + 100, y = real.y, z = real.z}, day = 10, hour = 12, wanted = 0, speed = 0, body = 1.0, engine = 1.0, turn = 0}
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) if e == ped or w.inside then return w.at end return w.place or real end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return w.dead == true and e ~= ped end) T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return w.inside end) T.fake("ENTITY::GET_ENTITY_SPEED", function() return w.speed end)
  T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true) T.fake("PATHFIND::IS_POINT_ON_ROAD", false) T.fake("ENTITY::GET_ENTITY_HEADING", function() return w.turn end)
  T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", function() return w.body end) T.fake("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", function() return w.engine end) T.fake("VEHICLE::SET_VEHICLE_BODY_HEALTH", nil) T.fake("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", nil)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.wanted end) T.fake("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", function(_, h) w.pose = h end) T.fake("TASK::CLEAR_PED_TASKS", nil) T.fake("PED::IS_PED_USING_SCENARIO_HASH", true)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0) T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 4) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return w.day end)
  T.fakeVh("mission", function() return w.story == true end) T.fakeVh("paused", function() return false end) T.fakeVh("model_key", function(e) if e == ped then return 0xC3 end return 0x11 end)
  T.fakeVh("road_near", function() if w.noRoad then return nil end return {x = real.x + 6, y = real.y + 4, z = real.z}, 0 end) T.fakeVh("world_to_screen", function() return nil end)
  luck(50)
  local cfg = T.need("cfg") T.keep(cfg) cfg.people, cfg.stolen = true, true
  local S = T.need("S") local far = S.far S.far = function(a, b) if w.noFar then return w.noFar end return far(a, b) end T.later(function() S.far = far end)
  T.later(function() T.need("yard").stop("switched off") T.set("who", nil) vh.store.delete("car-trade.who_C3") vh.store.delete("car-trade.deal") end)
  T.set("who", nil) vh.store.delete("car-trade.who_C3") T.need("mine")() T.set("ring", nil) T.set("lastDay", nil) T.set("others", {}, "=stage")
  T.purse(cash or 20000, bank or 100000) T.mark()
end
-- spot() looks 200 to 600 m away, and the test's road is a few steps from here: for that one look everything is 300 m away
local function look(what) w.noFar = 300 act(what) w.noFar = nil end
local function go(d) local at = V().at w.at = {x = at.x + d, y = at.y, z = at.z} T.wait(600) end
local function meet() go(100) T.till(8000, function() return V() == nil or V().q ~= nil or V().place == true end) T.wait(300) if V() then go(2) T.wait(400) end end

T.case("four ads a day", function()
  start()
  local S, newAds, BY, seen, low, high, bad, stolen = T.need("S"), T.need("newAds"), T.need("BY"), {}, 9, 0, 0, 0
  local function names() local out = {} for i, a in ipairs(my().ads) do out[i] = a.model .. a.price end return table.concat(out, " ") end
  local first = names() T.set("who", nil) T.need("mine")() T.ok("the same all day, also after a restart", #my().ads == 4 and names() == first, first)
  w.day = 11 T.set("lived", 0) T.need("mine")() T.ok("a day slept away brings no new ones", names() == first, names()) T.set("lived", 2400) T.need("mine")() T.ok("others on the next day", names() ~= first, names())
  local wild = 0
  for d = 1, 60 do
    w.day, my().deals = 1 + d % 28, 0 my().salt = d * 100 newAds()
    for _, a in ipairs(my().ads) do
      local k = BY[a.model] low, high = math.min(low, a.price / k.worth), math.max(high, a.price / k.worth) if k.kind.deals > 0 then wild = wild + 1 end
      seen[a.model] = true if next(a.faults) then bad = bad + 1 end if a.faults.stolen then stolen = stolen + 1 end
    end
  end
  local kinds = 0 for _ in pairs(seen) do kinds = kinds + 1 end
  T.ok("40 to 110 % of what they are worth", low >= .39 and high <= 1.11, string.format("%.2f to %.2f", low, high)) T.ok("a stranger gets no sports cars", wild == 0, wild .. " of 240") T.ok("many models", kinds >= 15, kinds .. " models")
  T.value("with a fault", bad .. " of 240") T.value("stolen", stolen .. " of 240") T.ok("some have faults, a few are stolen", bad > 60 and bad < 220 and stolen > 2 and stolen < 60, bad .. ", " .. stolen)
  my().deals = 12 local sport = 0 for d = 1, 30 do my().salt = d * 100 newAds() for _, a in ipairs(my().ads) do if BY[a.model].kind.deals > 0 then sport = sport + 1 end end end T.ok("after twelve deals they are there", sport > 20, sport .. " of 120")
  local known = 0 for m in pairs(BY) do if vh.find_model(m) then known = known + 1 else T.value("not in the list", m) end end T.ok("every model is in the menu's list", known == 44 or known > 40, known .. " models")
end)

T.case("what other mods see: car_wanted, car_offers, car_taken", function()
  start() ad({faults = {engine = true, stolen = true}})
  T.mark() T.emit("car_wanted", {}) T.wait(60) local n, v = T.sent("car_offers") local o = v and v.list[1]
  T.ok("asked: answered with what is for sale today", n == 1 and v.from == "car-trade" and #v.list == 4, n .. " answers") if not o then return end
  T.ok("as an ad shows it", o.id == "test-1" and o.model == "stanier" and o.name == "Stanier" and o.price == 9000 and o.state == 80 and o.seller == "Ray" and #o.note > 5, o.name .. ", $" .. o.price .. ", " .. o.state .. " %")
  T.ok("what is wrong with it stays hidden", o.faults == nil and o.stolen == nil and o.known == nil, "")
  T.mark() T.emit("car_taken", {id = "test-1"}) T.wait(60) n, v = T.sent("car_offers") T.ok("sold elsewhere: out of the list, and told at once", n == 1 and #v.list == 3 and v.list[1].id ~= "test-1", n .. " answers, " .. (v and #v.list or 0) .. " cars")
  local s = site() T.ok("not to be had here either", item(s.items, "Stanier").right == "sold" and s.pages.ad1[4].why == "It is sold", tostring(s.pages.ad1[4].why)) T.mark() act("view:test-1") T.ok("nobody leads you there", V() == nil and T.told("it is sold"), T.notices())
  T.mark() T.emit("car_taken", {id = "test-1"}) T.emit("car_taken", {id = "nobody"}) T.emit("car_taken", "x") T.wait(60) T.ok("the same again, or one we don't know: nothing", T.sent("car_offers") == 0, T.sent("car_offers") .. " answers")
  ad({id = "test-2"}) look("view:test-2") T.ok("on the way to one", V() ~= nil and V().ad.id == "test-2", "") T.mark() T.emit("car_taken", {id = "test-2"}) T.wait(60) T.ok("sold before you are there: off", V() == nil and T.told("somebody else has bought it"), T.notices())
  local a = ad({id = "test-3"}) T.mark() T.need("H", "=yard").buy(a) T.wait(60) n, v = T.sent("car_offers") local still = 0 for _, x in ipairs(v and v.list or {}) do if x.id == "test-3" then still = 1 end end T.ok("bought here: gone from their list as well", #my().cars == 1 and n == 1 and still == 0, n .. " answers")
end)

T.case("looking at a car: a fault, the price, the money", function()
  start() local a = ad({faults = {engine = true, gears = true}}) look("view:test-1") if not T.ok("on the map", V() ~= nil and T.told("Ray waits with the Stanier"), T.notices()) then return end
  meet() T.value("the seller", V() and V().q and "stands there" or "place only") T.value("the car", W() and "stands there" or "none") T.ok("a key to talk", T.told("Talk to Ray"), T.notices()) T.shot("a viewing")
  T.answer("use") T.wait(100) T.ok("five checks, two prices, buy or not", T.panel() ~= nil and #T.panel().options == 9 and option("less10").right == "55 in 100", T.panel() and #T.panel().options .. " options" or "none")
  T.mark() T.answer("engine") T.wait(500) T.ok("you bend over it", V().busy ~= nil and w.pose ~= nil, "") T.wait(3600) T.ok("tired", a.known.engine == true and T.told("The engine is tired. One more"), T.notices()) T.ok("it speaks for you: 75 in 100", option("less10") and option("less10").right == "75 in 100", option("less10") and option("less10").right or "none")
  T.answer("papers") T.wait(4200) T.ok("the papers are fine, and no time for a third", a.checked.papers and not a.known.gears and option("tyres").why == "They look at their watch", tostring(option("tyres") and option("tyres").why))
  T.answer("less10") T.wait(400) T.ok("10 % less", a.price == 8100 and option("less20").why == "The price stays now" and option("buy").right == "$8,100", "$" .. a.price)
  T.mark() T.answer("buy") T.wait(300) local n, e = T.sent("expense") local _, d = T.sent("date_add") T.ok("bought from the wallet", #my().cars == 1 and vh.cash() == 11900 and n == 1 and e.sum == 8100, "$" .. vh.cash()) T.ok("a date: three days", d ~= nil and d.day == T.need("S").day() + 3 and d.hour == 12, "")
  T.ok("the seller is gone, the car stays yours", V() == nil and (W() == nil or W().car == "test-1"), "") T.ok("you know of one fault only", my().cars[1].known.engine and not my().cars[1].known.gears and my().cars[1].faults.gears, "") T.shot("yours")
  T.ok("no sales tax on it", T.sent("untaxed") == 1, "")
end)

T.case("bargaining badly, and through the account", function()
  start(1000, 100000) w.luck = 90 local a = ad({price = 12000}) look("view:test-1") meet() T.answer("use") T.wait(100) T.answer("less20") T.wait(400) T.ok("no", a.price == 12000 and T.told("Ask me that once more"), T.notices())
  T.mark() T.answer("less10") T.wait(400) T.ok("asked once too often: gone", V() == nil and a.gone == true and T.told("has had enough"), T.notices())
  a = ad({id = "test-2", price = 12000}) look("view:test-2") meet() T.answer("use") T.wait(100) T.mark() T.answer("buy") T.wait(300) booked() T.ok("more than the wallet: from the account", #my().cars == 1 and vh.cash() == 1000 and vh.bank() == 88000, "$" .. vh.cash() .. ", $" .. vh.bank())
  T.set("who", nil) T.need("mine")() T.ok("kept for the next start", #my().cars == 1 and my().cars[1].paid == 12000 and my().ads[1].gone, "")
  car({id = "second"}) T.ok("two at once are the most", T.need("buyWhy")(ad({id = "test-3"})) == "Two cars at once are the most", "") T.purse(10, 100) my().cars = {} T.ok("not enough money", T.need("buyWhy")(ad({id = "test-4"})) == "Not enough money", "")
end)

T.case("a test drive", function()
  start() local a = ad({faults = {gears = true}}) look("view:test-1") meet() if not W() then return T.game("a car to drive", false, "none here") end
  local function round() T.answer("drive") T.wait(300) w.inside, w.speed = W().e, 12 for i = 1, 12 do w.at = {x = w.at.x + (i <= 6 and 50 or -50), y = w.at.y, z = w.at.z} T.wait(260) end w.speed = 0 end
  T.answer("use") T.wait(100) T.mark() round() T.wait(700) w.inside = nil T.till(4000, function() return T.panel() ~= nil end) T.ok("600 m and back: you felt it", a.known.gears == true and T.told("that is enough. Bring it back"), T.notices()) T.ok("they ask what you think", T.panel() ~= nil and T.told("The gearbox slips"), T.notices())
  T.answer("no") T.wait(100) T.ok("not for you: the ad stays", V() == nil and not a.gone, "")
  -- a dent, and one who drives off
  a = ad({id = "test-2"}) look("view:test-2") meet() T.answer("use") T.wait(100) T.answer("drive") T.wait(300) w.inside, w.speed = W() and W().e or w.ped, 12 T.wait(300) w.body = .5 for i = 1, 12 do w.at = {x = w.at.x + (i <= 6 and 50 or -50), y = w.at.y, z = w.at.z} T.wait(260) end w.speed = 0 T.wait(700) w.inside = nil T.till(4000, function() return T.panel() ~= nil end) T.ok("a dent: no word about the price any more", a.asked == 2 and option("less10") and option("less10").why ~= nil, tostring(a.asked))
  T.answer("no") T.wait(100) w.body = 1.0 a = ad({id = "test-3"}) look("view:test-3") meet() T.answer("use") T.wait(100) T.answer("drive") T.wait(300) w.inside, w.speed = W() and W().e or w.ped, 30 T.mark() w.at = {x = w.at.x + 1300, y = w.at.y, z = w.at.z} T.wait(700)
  local n, o = T.sent("offence") T.ok("driven off with: on record, and the ad is gone", V() == nil and n == 1 and o.grade == 2 and a.gone == true, n .. " offences") w.inside = nil
end)

T.case("put right, washed, brought", function()
  start() local c = car({faults = {engine = true, gears = true}, known = {engine = true}}) T.choose("Car", 1)
  T.ok("the dents and the fault you know of", T.says("To put it right") == "$1,900" or T.says("To put it right"):find("%$"), T.says("To put it right")) local cost = T.need("fixCost")(c)
  T.near("8 % of $12,000 for the engine, 40 % of the missing fifth", cost, 12000 * (.08 + .2 * .4), 60) T.mark() T.press("Have an expert look at it") T.ok("an expert finds the gearbox", c.known.gears and vh.cash() == 19850 and T.told("The gearbox slips"), T.notices())
  cost = T.need("fixCost")(c) T.mark() T.press("Put it right") T.wait(100) T.ok("paid, two minutes", c.work ~= nil and vh.cash() == 19850 - cost and c.spent == 150 + cost and T.sent("expense") == 1, "$" .. vh.cash()) T.ok("not for sale meanwhile", T.need("sellWhy")(c) == "It is in the workshop", "")
  c.work = 1 T.wait(1300) T.ok("ready: like new, nothing wrong", c.work == nil and c.state == 1 and next(c.faults) == nil, tostring(c.state))
  T.mark() w.at = {x = w.real.x + 40, y = w.real.y, z = w.real.z} w.noFar = 60 T.press("Bring it here") w.noFar = nil T.till(6000, function() return W() ~= nil and W().ready end)
  if not W() then return T.game("your car, brought to you", false, T.notices()) end T.ok("it stands by the road", W().car == c.id and T.told("stands by the road near you"), T.notices()) T.shot("brought to you")
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", W().e, true) w.at = {x = at.x + 2, y = at.y, z = at.z} T.wait(100) T.press("Wash and polish it") T.ok("at the rims", V() ~= nil and V().kind == "wash", T.notices()) for _ = 1, 3 do if V() and V().busy then V().busy.till = 0 end T.wait(400) end T.ok("it shines", c.clean == true and V() == nil, tostring(c.clean))
  w.body = .6 T.wait(2300) T.near("dents count at once", c.state, .76, .02) w.at = {x = at.x + 300, y = at.y, z = at.z} T.fake("ENTITY::IS_ENTITY_ON_SCREEN", false) T.wait(2300) T.ok("left behind: back in the yard", W() == nil and T.told("back in your yard"), T.notices())
end)

T.case("three kinds of buyers", function()
  start(0, 100000) local offerFor, B = T.need("H", "=yard").offerFor, T.need("BUYERS")
  local c = car({state = 1, faults = {crash = true}, known = {crash = true}}) c.sale = {price = 12000, wait = 999, n = 3}
  w.luck = 80 local quiet = offerFor(c, B[2], {}, false) w.luck = 50 local v = {} local seen = offerFor(c, B[2], v, false) local again = offerFor(c, B[2], v, false)
  T.ok("the careful one finds 75 in 100", quiet == 11000 and seen < quiet and v.found.crash, "$" .. quiet .. ", $" .. seen) T.ok("asked again: the same sum", again == seen, "$" .. again) w.luck = 100
  T.ok("said honestly: less off than when they find it", offerFor(c, B[2], {}, true) > seen and offerFor(c, B[2], {}, true) < quiet, "$" .. offerFor(c, B[2], {}, true)) T.ok("the bargain hunter pays less, the one in love more", offerFor(c, B[1], {}, false) < quiet and offerFor(c, B[3], {}, false) > quiet, "$" .. offerFor(c, B[1], {}, false) .. ", $" .. offerFor(c, B[3], {}, false))
  T.ok("never above your ad by more than 2 %", offerFor(c, B[3], {share = 1.3, found = {}}, false) == 12200, "$" .. offerFor(c, B[3], {share = 1.3, found = {}}, false))
  -- one from the call to the money
  w.luck = 50
  c.sale = nil c.faults, c.known = {}, {} T.choose("Price in your ad", "Fair") T.press("Put an ad in the paper") T.ok("your ad: two will ring", c.sale ~= nil and c.sale.price == 12000 and c.sale.n == 2, c.sale and "$" .. c.sale.price or "none")
  c.sale.wait = 1 T.mark() T.till(4000, function() return T.sent("phone_call") > 0 end) local n, call = T.sent("phone_call") T.ok("somebody rings", n == 1 and call.from == "car-trade" and #call.answers == 3 and call.text:find("Stanier", 1, true) ~= nil, n .. " calls") T.wait(800)
  T.ok("nobody has Phone apps: the menu's own call", T.panel() ~= nil and T.panel().kind == "call", T.panel() and T.panel().kind or "none") w.noFar = 120 T.answer("yes") T.wait(60) w.noFar = nil
  if not T.ok("they come", V() ~= nil and V().kind == "sale", T.notices()) then return end meet() T.shot("a buyer") T.answer("use") T.wait(100) local sum = V().sum T.ok("an offer", T.panel() ~= nil and option("take").right:find("%$") ~= nil and sum == 11000, "$" .. tostring(sum))
  T.answer("more") T.wait(400) T.ok("one in two: 6 % more", V().sum == 11700 and option("more").why ~= nil, "$" .. V().sum) T.mark() T.answer("take") T.wait(300) booked()
  local k, i = T.sent("income") T.ok("over $5,000: into the account", vh.bank() == 111700 and vh.cash() == 0, "$" .. vh.bank()) T.ok("told with what it had cost", k == 1 and i.sum == 11700 and i.kind == "sale" and i.cost == 8000, k .. " times") T.ok("a deal more, the car is gone", #my().cars == 0 and my().deals == 1 and my().profit == 3700 and T.sent("date_drop") == 1, "$" .. my().profit) T.ok("nothing runs", V() == nil, "")
  -- a phone that rings, and the wrong papers
  c = car({faults = {stolen = true}}) c.sale = {price = 12000, wait = 1, n = 1} T.mark() T.till(4000, function() return T.sent("phone_call") > 0 end) T.emit("phone_rings", {from = "car-trade", id = "buyer"}) T.wait(800) T.ok("Phone apps has it: no second call", T.panel() == nil, "") w.luck = 60
  w.noFar = 120 T.emit("phone_answer", {from = "car-trade", id = "buyer", answer = "come"}) T.wait(100) w.noFar = nil T.mark() if V() then meet() T.answer("use") T.wait(200) end local f, o = T.sent("offence") T.ok("they read the papers: no deal, on record", V() == nil and f == 1 and o.grade == 1 and c.known.stolen == true and c.sale == nil, f .. " offences")
end)

T.case("what Car care tells of it", function()
  start(20000, 100000) local dealer, key = T.need("dealerPrice"), tostring(vh.find_model("stanier"))
  local function tells(km, crashes, services) T.emit("car_life", {key = key, km = km, crashes = crashes, services = services, worth = .8, model = "Stanier"}) T.wait(60) end
  local c = car({state = 1}) local clean = dealer(c) T.ok("nobody tells anything: the price as ever", clean == 7200 and T.says("What it went through") == "nothing that counts", "$" .. clean)
  T.need("askLife")(c) T.mark() tells(400, 6, 0) T.ok("what was before you bought it does not count", dealer(c) == clean and c.life.before.crashes == 6, "$" .. dealer(c))
  tells(430, 9, 0) T.ok("three crashes: 9 % less, and it says why", dealer(c) == T.need("round")(12000 * .91 * .6) and T.says("What it went through") == "3 crashes: 9 % less", "$" .. dealer(c) .. ", " .. T.says("What it went through"))
  tells(700, 30, 0) T.ok("never less than 23 % off", dealer(c) == T.need("round")(12000 * .77 * .6) and T.says("What it went through"):find("never serviced", 1, true) ~= nil, T.says("What it went through"))
  tells(490, 6, 1) T.ok("serviced and whole: 3 % more", dealer(c) == T.need("round")(12000 * 1.03 * .6) and T.says("What it went through") == "well looked after: 3 % more", "$" .. dealer(c))
  T.need("save")() T.set("who", nil) T.need("mine")() T.ok("still known after a restart", my().cars[1].life.services == 1, "")
  T.emit("car_life", 5) T.emit("car_life", {km = 3}) tells("x", -3, nil) T.ok("nonsense breaks nothing", dealer(my().cars[1]) == clean, "$" .. dealer(my().cars[1]))
end)

T.case("three days, and a stolen one", function()
  start(0, 100000) local c = car({state = .5, faults = {engine = true}}) c.due = T.need("S").day() + 1 T.wait(1200) T.ok("not yet", #my().cars == 1, "") local price = T.need("dealerPrice")(c) T.ok("60 % of what it is worth", price == T.need("round")(12000 * (.45 + .55 * .5) * .83 * .6), "$" .. price)
  T.mark() w.day = 11 T.wait(2200) booked() local n, i = T.sent("income") T.ok("over: a dealer has it, nothing is left", #my().cars == 0 and n == 1 and i.sum == price and T.sent("date_drop") == 1, "$" .. (i and i.sum or 0)) T.ok("the money is yours", vh.cash() + vh.bank() == 100000 + price, "$" .. vh.cash() + vh.bank())
  c = car({faults = {stolen = true}}) w.luck = 40 T.mark() w.day = 12 T.wait(1300) local k, o = T.sent("offence") T.ok("the police fetch a stolen one", #my().cars == 0 and k == 1 and o.grade == 1 and T.sent("mail") == 1, k .. " offences") car({id = "x", faults = {stolen = true}}) T.toggle("Some cars are stolen", false) w.day = 13 T.wait(1300) T.ok("switched off: nobody asks", #my().cars == 1, "")
end)

T.case("nobody in person, and the ways out", function()
  start() T.toggle("Sellers and buyers in person", false) local a = ad({faults = {gears = true}}) look("view:test-1") meet() T.ok("no car, nobody: the talk is the same", W() == nil and V() and V().q == nil and T.told("Talk to Ray"), T.notices()) T.answer("use") T.wait(100) T.mark() T.answer("drive") T.wait(4700) T.ok("they drive it for you", a.known.gears == true and T.told("They drive it round the block"), T.notices())
  T.answer("no") T.wait(100) local function begins() ad({id = "way" .. math.random(3, 9), checked = {}}) my().ads[1].id = "way" look("view:way") return V() ~= nil end
  begins() T.mark() T.emit("player_died", {}) T.wait(60) T.ok("you die: over, nothing paid", V() == nil and vh.cash() == 20000, "") begins() w.story = true T.wait(400) T.ok("a mission: over", V() == nil, "") w.story = false begins() T.press("Call it off") T.ok("called off", V() == nil and T.told("called off"), T.notices())
  begins() T.emit("player_spawned", {}) T.wait(60) T.ok("a save is loaded: over", V() == nil, "") begins() go(30) T.wait(300) go(260) T.wait(400) T.ok("you drove on", V() == nil and T.told("you drove on"), T.notices()) w.noRoad = true T.mark() act("view:way") T.ok("no road here", V() == nil and T.told("no road around here"), T.notices())
  -- the phone
  w.noRoad = false car() my().ads[1].checked, my().ads[1].known = {engine = true}, {} local s = site() T.ok("a page for each ad and each car", s.name == "Used cars" and s.pages.ad4 ~= nil and s.pages.car1 ~= nil and item(s.items, "Your cars, 1 of 2") ~= nil, #s.items .. " lines") T.ok("what you know of it", s.pages.ad1[3].text:find("The engine is", 1, true) ~= nil, s.pages.ad1[3].text)
  T.mark() act("sell3:test-c") T.ok("sold from there: one rings at the high price", my().cars[1].sale and my().cars[1].sale.n == 1, T.notices()) act("down:test-c") T.ok("ad down", my().cars[1].sale == nil, "") local d local ear = vh.on("docs", function(_, v) if v.from == "car-trade" then d = v end end) T.emit("docs_ask", {}) T.wait(80) vh.off(ear) T.ok("the contract in Documents", d and #d.list == 1 and d.list[1].group == "Vehicles", "")
  act("dealer:test-c") booked() T.ok("a dealer, at once", #my().cars == 0 and my().deals == 1, T.notices()) act("bring:gone") act("nonsense") T.ok("nonsense does nothing", V() == nil, "")
end)
