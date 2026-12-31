-- Test of Car trade (docs/mod-tests.md): the ads, a viewing from the first look to the price, repairs, three kinds of buyers, the end of
-- the three days. The place is a few steps from where you really stand, so that car and people are in the picture; where YOU stand is
-- faked, and what a car is told to be. The money is the test's own.
-- As if nobody had come for a long time and no trouble was near: what the shared gap (stage.lua) keeps.
local function long_ago(chunk)
  for _, k in ipairs({"calledAt", "harmAt", "restAt", "sceneAt"}) do T.set(k, -1e9, chunk or "=stage") end
  T.set("turns", {}, chunk or "=stage")
end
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
  c.at = {x = w.real.x, y = w.real.y, z = w.real.z, h = 0}      -- 100 m from you
  for k, v in pairs(o or {}) do c[k] = v or nil end
  my().cars[#my().cars + 1] = c return c
end
local function start(cash, bank)                  -- a stranger at noon on the tenth, 100 m from the place of the next car
  local ped = vh.native("PLAYER::PLAYER_PED_ID")
  local real = vh.native("ENTITY::GET_ENTITY_COORDS", ped, true)
  local bought = T.need("receipts").list for i = #bought, 1, -1 do bought[i] = nil end      -- the clock of this case may stand earlier: no question about what the last one bought
  w = {ped = ped, real = real, at = {x = real.x + 100, y = real.y, z = real.z}, day = 10, hour = 12, wanted = 0, speed = 0, body = 1.0, engine = 1.0, turn = 0}
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) if e == ped or w.inside then return w.at end return w.place or real end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return w.dead == true and e ~= ped end) T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return w.inside end) T.fake("ENTITY::GET_ENTITY_SPEED", function() return w.speed end)
  T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true) T.fake("PATHFIND::IS_POINT_ON_ROAD", false) T.fake("ENTITY::GET_ENTITY_HEADING", function() return w.turn end)
  T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", function() return w.body end) T.fake("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", function() return w.engine end) T.fake("VEHICLE::SET_VEHICLE_BODY_HEALTH", nil) T.fake("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", nil)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.wanted end) T.fake("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", function(_, h) w.pose = h end) T.fake("TASK::CLEAR_PED_TASKS", nil) T.fake("PED::IS_PED_USING_SCENARIO_HASH", true)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0) T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 4) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return w.day end)
  T.fakeVh("mission", function() return w.story == true end) T.fakeVh("paused", function() return false end) T.fakeVh("model_key", function(e) if e == ped or e == 900001 then return 0xC3 end return 0x11 end)
  T.fakeVh("road_near", function() if w.noRoad then return nil end return {x = real.x + 6, y = real.y + 4, z = real.z}, 0 end) T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("nearby_vehicles", function() return {} end) T.fakeVh("nearby_people", function() return {} end)      -- where you really stand may be a full car park
  luck(50)
  local cfg = T.need("cfg") T.keep(cfg) cfg.people, cfg.stolen, cfg.after = true, true, true T.set("locked", false)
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
  local dead = ad({id = "test-9"}) look("view:test-9") V().scared = true w.at = {x = V().at.x, y = V().at.y, z = V().at.z} T.mark() T.wait(700) T.ok("the seller was killed: nobody sells that car any more", V() == nil and dead.gone == true and T.told("nobody wants to talk about cars"), T.notices())
  ad({id = "test-2"}) look("view:test-2") T.ok("on the way to one", V() ~= nil and V().ad.id == "test-2", "") T.mark() T.emit("car_taken", {id = "test-2"}) T.wait(60) T.ok("sold before you are there: off", V() == nil and T.told("somebody else has bought it"), T.notices())
  local a = ad({id = "test-3"}) T.mark() T.need("H", "=yard").buy(a) T.wait(60) n, v = T.sent("car_offers") local still = 0 for _, x in ipairs(v and v.list or {}) do if x.id == "test-3" then still = 1 end end T.ok("bought here: gone from their list as well", #my().cars == 1 and n == 1 and still == 0, n .. " answers")
end)

T.case("looking at a car: a fault, the price, the money", function()
  start() local a = ad({faults = {engine = true, gears = true}}) look("view:test-1") if not T.ok("on the map", V() ~= nil and T.told("Ray waits with the Stanier"), T.notices()) then return end
  meet() T.value("the seller", V() and V().q and "stands there" or "place only") T.value("the car", W() and "stands there" or "none") T.ok("a key to talk", T.told("Talk to Ray"), T.notices()) T.shot("a viewing")
  T.answer("use") T.wait(100) T.ok("five checks, two prices, buy or not", T.panel() ~= nil and #T.panel().options == 9 and option("less10").right == "55 in 100", T.panel() and #T.panel().options .. " options" or "none")
  T.mark() T.answer("engine") T.wait(500) T.ok("you bend over it", V().busy ~= nil and w.pose ~= nil, "") T.till(3600, function() return a.known.engine ~= nil end) T.wait(60) T.ok("tired", a.known.engine == true and T.told("The engine is tired. One more"), T.notices()) T.ok("it speaks for you: 75 in 100", option("less10") and option("less10").right == "75 in 100", option("less10") and option("less10").right or "none")
  T.answer("papers") T.till(4200, function() return a.checked.papers ~= nil and not V().busy end) T.wait(60) T.ok("the papers are fine, and no time for a third", a.checked.papers and not a.known.gears and option("tyres").why == "They look at their watch", tostring(option("tyres") and option("tyres").why))
  T.answer("less10") T.wait(400) T.ok("10 % less", a.price == 8100 and option("less20").why == "The price stays now" and option("buy").right == "$8,100", "$" .. a.price)
  T.mark() T.answer("buy") T.wait(300) local n, e = T.sent("expense") local _, d = T.sent("date_add") do local k, b = T.sent("car_bought") T.ok("told as stock, which needs no papers", k == 1 and b.trade == true and b.sum == 8100, tostring(k)) end T.ok("bought from the wallet", #my().cars == 1 and vh.cash() == 11900 and n == 1 and e.sum == 8100, "$" .. vh.cash()) T.ok("a date: three days", d ~= nil and d.day == T.need("S").day() + 3 and d.hour == 12, "")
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

T.case("put right, washed, where it stands", function()
  start() local c = car({faults = {engine = true, gears = true}, known = {engine = true}}) T.choose("Car", 1)
  T.ok("the dents and the fault you know of", T.says("To put it right") == "$1,900" or T.says("To put it right"):find("%$"), T.says("To put it right")) local cost = T.need("fixCost")(c)
  T.near("8 % of $12,000 for the engine, 40 % of the missing fifth", cost, 12000 * (.08 + .2 * .4), 60) T.mark() T.press("Have an expert look at it") T.ok("an expert finds the gearbox", c.known.gears and vh.cash() == 19850 and T.told("The gearbox slips"), T.notices())
  cost = T.need("fixCost")(c) T.mark() T.press("Put it right") T.wait(100) T.ok("paid, two minutes", c.work ~= nil and vh.cash() == 19850 - cost and c.spent == 150 + cost and T.sent("expense") == 1, "$" .. vh.cash()) T.ok("not for sale meanwhile", T.need("sellWhy")(c) == "It is in the workshop", "")
  c.work = 1 T.wait(1300) T.ok("ready: like new, nothing wrong", c.work == nil and c.state == 1 and next(c.faults) == nil, tostring(c.state))
  T.mark() c.at = {x = w.real.x, y = w.real.y, z = w.real.z, h = 0} w.at = {x = w.real.x + 40, y = w.real.y, z = w.real.z} T.till(8000, function() return W() ~= nil and W().ready end)
  if not W() then return T.game("your car, where you left it", false, T.notices()) end T.ok("it stands at its place, and nobody says a word", W().car == c.id and T.notices() == "", T.notices()) T.shot("where you left it")
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", W().e, true) w.at = {x = at.x + 2, y = at.y, z = at.z} T.wait(100) T.press("Wash and polish it") T.ok("at the rims", V() ~= nil and V().kind == "wash", T.notices()) for _ = 1, 3 do if V() and V().busy then V().busy.till = 0 end T.wait(400) end T.ok("it shines", c.clean == true and V() == nil, tostring(c.clean))
  w.body = .6 T.wait(1300) T.near("dents count at once", c.state, .76, .02) w.at = {x = at.x + 300, y = at.y, z = at.z} T.fake("ENTITY::IS_ENTITY_ON_SCREEN", false) w.at.x = at.x + 400 T.wait(1300) T.ok("left behind: it stays, out of the world", W() == nil and c.at ~= nil and T.need("yard").where(c):find("^in ") ~= nil, T.need("yard").where(c))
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

T.case("sellers have a reason and a memory", function()
  start() local F, Y = T.need("folk"), T.need("yard") local a = ad() local r = F.reason(a) local s = site() local p = s.pages.ad1 T.ok("the page lets you ask", p[#p].text == "Ask why it is for sale", tostring(p[#p].text))
  local was = Y.odds(a, 10) T.mark() act("why:test-1") T.ok("asked: you hear it, and it counts", a.heard and T.told(r.text) and Y.odds(a, 10) == was + r.by, T.notices()) T.need("save")() T.set("who", nil) T.need("mine")() T.ok("still known after a restart", my().ads[1].heard == true, "")
  a = ad({id = "test-5"}) look("view:test-5") meet() T.answer("use") T.wait(100) T.ok("first the car: no room for the question", option("why") == nil and #T.panel().options == 9, "") T.answer("tyres") T.wait(4200) T.ok("then you can ask, and it costs no patience", option("why") ~= nil and V().patience == 1, tostring(V().patience))
  T.answer("why") T.wait(400) T.ok("the answer", T.panel().text == F.reason(a).text and option("why") == nil, T.panel().text) T.answer("buy") T.wait(300) T.ok("remembered: you bought one", my().folk.Ray and my().folk.Ray.n == 1, "") my().cars = {} my().folk.Ray.n = 2
  a = ad({id = "test-6"}) T.ok("easier to talk to", Y.odds(a, 10) == 65 + 0, tostring(Y.odds(a, 10))) look("view:test-6") meet() T.ok("one check more", V().patience == 3, tostring(V().patience)) T.answer("use") T.wait(100) T.ok("greets you", T.panel().text:find("You again!", 1, true) == 1, T.panel().text) T.answer("no") T.wait(60)
  F.robbed("Ray") T.mark() act("view:test-6") T.ok("a stolen test car is not forgiven", V() == nil and T.told("Ray does not want to see you again") and site().pages.ad1[4].why == "Ray does not want to see you again", T.notices())
  local stolen, friend = 0, 0 for i = 1, 200 do local x = {id = "z" .. i, model = "stanier", faults = {stolen = i <= 100 or nil}, seller = "Ray"} if F.reason(x).text:find("for a friend", 1, true) then if i <= 100 then stolen = stolen + 1 else friend = friend + 1 end end end T.ok("a friend's car is often stolen, not always", stolen > 40 and stolen < 80 and friend < 15, stolen .. ", " .. friend)
end)

local function sold(hidden, more)                 -- a car with a tired engine sold to somebody by that name; WHO finds out tomorrow
  local c = car({id = "s" .. math.floor(vh.ticks()) .. #my().claims, faults = {engine = true}, known = hidden and {engine = true} or {}}) local o = {sort = "careful", hidden = hidden and {"engine"} or {}, missed = hidden and {} or {"engine"}} for k, v in pairs(more or {}) do o[k] = v end
  T.need("sell")(c, 5000, "Robin Hale", nil, o) booked() return c
end
local function complains() w.day = w.day + 1 T.mark() T.till(4000, function() return my().claims[1] == nil or my().claims[1].till ~= nil end) T.wait(100) return my().claims[1] end
T.case("a fault you hid comes back", function()
  start(10000, 100000) w.luck = 20 T.set("calledAt", vh.ticks(), "=stage") local c = sold(true) local k = my().claims[1] T.ok("sold: you have the money, somebody will find out", vh.cash() == 15000 and k and k.who == "Robin Hale" and k.knew and k.cost == 960 and k.till == nil and my().circle["Robin Hale"].n == 1, "$" .. vh.cash())
  T.need("save")() T.set("who", nil) T.need("mine")() T.ok("still so after a restart", #my().claims == 1 and my().claims[1].faults[1] == "engine", "") T.ok("nothing on the same day", site().pages.claim1 == nil, "") k = complains() local n, mail = T.sent("mail")
  if not T.ok("the next day: a letter", k and k.till ~= nil and n == 1 and mail.from == "car-trade" and mail.sender == "Robin Hale" and mail.text:find("The engine is tired", 1, true) ~= nil, T.notices()) then return end T.ok("no call: somebody else rang a moment ago", T.sent("phone_call") == 0, "")
  T.mark() T.emit("contacts_ask", {}) T.wait(100) local _, list = T.sent("contacts") T.ok("in Contacts, with four answers", list and list.list[1].name == "Robin Hale" and #list.list[1].acts == 4, "") local p = site().pages.claim1 T.ok("and on the page", p and #p == 6 and p[3].text == "Pay for the repair, $960", p and p[3].text)
  T.mark() T.emit("contact_call", {from = "car-trade", id = "claim:" .. k.id, act = "repair"}) T.wait(200) local _, e = T.sent("expense") T.ok("paid once, booked, settled", vh.cash() == 14040 and e.sum == 960 and e.t ~= nil and #my().claims == 0 and not my().circle["Robin Hale"].sore, "$" .. vh.cash()) act("repair:" .. k.id) T.ok("not twice", vh.cash() == 14040, "$" .. vh.cash())
  -- taken back
  local deals, profit = my().deals, my().profit c = sold(true) local had = vh.cash() k = complains() act("back:" .. k.id) booked() T.ok("taken back: the money goes, the car is yours again", vh.cash() == had - 5000 and #my().cars == 1 and my().cars[1].id == c.id and my().cars[1].known.engine and my().cars[1].due == T.need("S").day() + 3, "$" .. vh.cash()) T.ok("as if never sold", my().deals == deals and my().profit == profit, my().deals .. " deals, $" .. my().profit) my().cars = {}
  -- said you did not know, and turned down
  c = sold(true) k = complains() w.luck = 90 T.mark() act("sorry:" .. k.id) T.ok("not believed", k.asked and #my().claims == 1 and T.told("I do not believe a word"), T.notices()) T.emit("economy", {}) w.luck = 10 T.mark() act("never:" .. k.id) local b, bill = T.sent("bill") local d, deed = T.sent("deed")
  T.ok("turned down: angry, your name suffers, and the court", #my().claims == 0 and my().circle["Robin Hale"].sore and my().word == -1 and b == 1 and bill.amount == 1450 and d == 1 and deed.what == "cheated", b .. " bills, " .. T.notices())
  w.luck = 20 c = sold(false) k = complains() T.ok("one you knew nothing of", k and not k.knew, "") had = vh.cash() act("sorry:" .. k.id) T.wait(200) T.ok("believed: half", vh.cash() == had - 480 and #my().claims == 0, "$" .. had - vh.cash())
  c = sold(true) k = complains() had = vh.cash() w.day = w.day + 3 T.mark() T.wait(1300) T.ok("no answer: turned down, nothing paid", #my().claims == 0 and T.told("has waited long enough") and vh.cash() == had, T.notices())
  -- L3-61: the part was started anew while the payment for a claim was on its way: "paying" is not in the store, and the claim was turned down although it was paid
  do c = sold(true) k = complains() k.paying = nil w.day = w.day + 3
    local part = T.need("H", "=folk") local busy = part.busy part.busy = function() return true end
    T.wait(1300) T.ok("a payment is on its way: nobody is turned down meanwhile", #my().claims == 1, #my().claims)
    part.busy = busy my().claims = {} end
end)

T.case("how a complaint comes, and when not", function()
  start(10000, 100000) w.luck = 20 long_ago() sold(true) local k = complains() T.wait(800) T.ok("a call, for nobody rang for a while", T.sent("phone_call") == 1 and T.panel() ~= nil and T.panel().kind == "call", T.notices()) T.answer("yes") T.wait(200) T.ok("yes: the repair", #my().claims == 0 and vh.cash() == 14040, "$" .. vh.cash())
  long_ago() sold(true) k = complains() T.emit("phone_rings", {from = "car-trade", id = "claim:" .. k.id}) T.wait(800) T.ok("Phone apps has it", T.panel() == nil, "") T.emit("phone_answer", {from = "car-trade", id = "claim:" .. k.id, answer = "never"}) T.wait(60) T.ok("answered there", #my().claims == 0 and T.told("hangs up"), T.notices())
  w.luck = 90 sold(true) T.ok("not everybody finds it", #my().claims == 0, "") w.luck = 20 T.toggle("Buyers come back to you", false) sold(true) T.ok("switched off: nobody", #my().claims == 0, "") T.toggle("Buyers come back to you", true)
  local c = car({id = "hot", faults = {stolen = true}, known = {stolen = true}}) T.need("sell")(c, 3000, "Jo Lindgren", nil, {sort = "hunter", hidden = {"stolen"}}) booked() T.ok("a stolen one", my().claims[1] and my().claims[1].stolen, "") w.day = w.day + 1 T.mark() T.wait(1300) local n, o = T.sent("offence") T.ok("comes back with the police", n == 1 and o.grade == 2 and o.from == "car-trade" and #my().claims == 0 and my().circle["Jo Lindgren"].sore, n .. " offences")
  sold(true) w.story = true w.day = w.day + 1 T.mark() T.wait(1300) T.ok("not in a mission", my().claims[1].till == nil and T.sent("mail") == 0, "") w.story = false T.emit("custody", {on = true}) T.wait(1300) T.ok("not in a cell, and nobody shows a car there", my().claims[1].till == nil and T.need("yard").why() == "Not while you are locked up" and T.need("buyWhy")(ad()) == "Not while you are locked up", "")
  c = car({id = "cell"}) c.due = T.need("S").day() T.wait(1200) T.ok("and no dealer takes yours meanwhile", #my().cars == 1, "") T.emit("custody", 7) T.emit("custody", {on = false}) T.wait(1200) T.ok("out: a day is left, and the letter comes", #my().cars == 1 and c.due > T.need("S").day() and my().claims[1].till ~= nil, "") T.need("receipts") T.need("folk").undo(my().claims[1].id) T.ok("an older save without the sale: no complaint", #my().claims == 0, "")
  my().claims = {{id = 1}, 5, {id = "x", car = {model = "nothing"}, faults = {}, due = 1}} T.need("save")() T.set("who", nil) T.need("mine")() T.ok("rubbish in the store is left out", #my().claims == 0 and my().word >= -3, #my().claims)
end)

T.case("regulars, and what your word is worth", function()
  start(0, 100000) local F, B = T.need("folk"), T.need("BUYERS") w.luck = 20 local x = F.caller(B[2]) T.ok("a name and a reason", x.name == "Robin Hale" and x.reason ~= "" and x.pays[1] == 92 and x.finds == 75 and x.n == 0, x.name) my().circle["Kit Moreno"] = {n = 2, kind = "careful"}
  x = F.caller(B[2]) T.ok("somebody comes back: pays more, looks less", x.name == "Kit Moreno" and x.pays[1] == 96 and x.finds == 55, x.name) my().circle["Kit Moreno"].sore = true x = F.caller(B[2]) T.ok("not after a quarrel", x.name ~= "Kit Moreno", x.name) my().circle["Kit Moreno"].sore = nil
  my().word = 3 T.ok("a good name: one more rings, all pay more", F.ringers(2) == 3 and F.caller(B[1]).pays[1] == 78 + 3 + 4, tostring(F.ringers(2))) my().word = -3 T.ok("a bad one: one less, but never nobody", F.ringers(2) == 1 and F.ringers(1) == 1 and T.says("Your name in town") == "people warn of you", "") my().word = 0
  local c = car({state = 1}) c.sale = {price = 12000, wait = 1, n = 1} T.mark() T.till(4000, function() return T.sent("phone_call") > 0 end) local _, call = T.sent("phone_call") T.ok("the call says who it is", call and call.name == "Kit Moreno" and call.text:find("you know me", 1, true) ~= nil, call and call.text) T.wait(800) w.noFar = 120 T.answer("yes") T.wait(60) w.noFar = nil if not V() then return T.ok("they come", false, T.notices()) end
  meet() T.answer("use") T.wait(100) local sum = V().sum T.ok("a price for regulars", option("regular") ~= nil and option("regular").right == "5 % less", "") T.answer("regular") T.wait(400) T.till(4000, function() return V() == nil or option("regular") ~= nil end) if not V() then return T.ok("they stay for the answer", false, "") end T.ok("5 % less", V().sum == T.need("round")(sum * .95) and (option("regular") or {}).why == "You have given it", "$" .. V().sum) T.shot("a regular") T.answer("take") T.wait(300) booked() T.ok("and your word is worth more", my().word == 1 and my().circle["Kit Moreno"].n == 3 and #my().cars == 0, tostring(my().word))
end)

T.case("the account shows it after all", function()
  start(0, 100000) local b, taken, given = 100000, 0, 0 T.fakeVh("bank", function() return b end) T.fakeVh("bank_take", function(v) taken = taken + v return true end) T.fakeVh("bank_add", function(v) given = given + v return true end)
  local a = ad({price = 30000}) T.need("H", "=yard").buy(a) T.wait(1200) T.ok("asked for, not there", #my().cars == 0 and taken == 30000 and a.gone, "$" .. taken) T.set("till", 0, "=purse") T.wait(1200) T.ok("given up: for sale again", not a.gone and T.told("did not book it"), T.notices())
  b = 70000 T.wait(1200) T.ok("booked after all: the money comes back", given == 30000 and #my().cars == 0, "$" .. given) T.wait(1200) T.ok("once", given == 30000, "$" .. given)
end)

T.case("a payment for the other character", function()
  start(20000, 100000) local D = T.need("DONE", "=purse") local s = {who_AA = {deals = 1, profit = 100, cars = {{id = "o1", model = "stanier", state = 1, paid = 5000, spent = 0, due = 20}}, ads = {}}} T.fakeVh("store", {get = function(k, d) if s[k] ~= nil then return s[k] end return d end, set = function(k, v) s[k] = v end})
  T.mark() D.sold({kind = "sold", who = "AA", id = "o1", got = 6000, buyer = "Robin Hale"}, true) D.buy({kind = "buy", who = "AA", id = "o2", ad = {model = "bison", state = 1, faults = {}, known = {}, price = 9000}}, true) T.wait(60)
  T.ok("it lands in that store, not with you", #my().cars == 0 and my().deals == 0 and s.who_AA.deals == 2 and s.who_AA.profit == 1100 and #s.who_AA.cars == 1 and s.who_AA.cars[1].id == "o2", #s.who_AA.cars .. " cars") T.ok("and is booked", T.sent("income") == 1 and T.sent("expense") == 1, "")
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
  start() T.toggle("Sellers and buyers in person", false) local a = ad({faults = {gears = true}}) look("view:test-1") meet() T.ok("no car, nobody: the talk is the same", W() == nil and V() and V().q == nil and T.told("Talk to Ray"), T.notices()) T.answer("use") T.wait(100) T.mark() T.answer("drive") T.till(4700, function() return a.known.gears ~= nil end) T.wait(60) T.ok("they drive it for you", a.known.gears == true and T.told("They drive it round the block"), T.notices())
  T.answer("no") T.wait(100) local function begins() ad({id = "way" .. math.random(3, 9), checked = {}}) my().ads[1].id = "way" look("view:way") return V() ~= nil end
  begins() T.mark() T.emit("player_died", {}) T.wait(60) T.ok("you die: over, nothing paid", V() == nil and vh.cash() == 20000, "") begins() w.story = true T.wait(400) T.ok("a mission: over", V() == nil, "") w.story = false begins() T.press("Call it off") T.ok("called off", V() == nil and T.told("called off"), T.notices())
  begins() T.emit("player_spawned", {}) T.wait(60) T.ok("a save is loaded: over", V() == nil, "") begins() go(30) T.wait(300) go(260) T.wait(400) T.ok("you drove on", V() == nil and T.told("you drove on"), T.notices()) w.noRoad = true T.mark() act("view:way") T.ok("no road here", V() == nil and T.told("no road around here"), T.notices())
  -- the phone
  w.noRoad = false car() my().ads[1].checked, my().ads[1].known = {engine = true}, {} local s = site() T.ok("a page for each ad and each car", s.name == "Used cars" and s.pages.ad4 ~= nil and s.pages.car1 ~= nil and item(s.items, "Your cars, 1 of 2") ~= nil, #s.items .. " lines") T.ok("what you know of it", s.pages.ad1[3].text:find("The engine is", 1, true) ~= nil, s.pages.ad1[3].text)
  T.mark() act("sell3:test-c") T.ok("sold from there: one rings at the high price", my().cars[1].sale and my().cars[1].sale.n == 1, T.notices()) act("down:test-c") T.ok("ad down", my().cars[1].sale == nil, "") local d local ear = vh.on("docs", function(_, v) if v.from == "car-trade" then d = v end end) T.emit("docs_ask", {}) T.till(3000, function() return d ~= nil end) vh.off(ear) T.ok("the contract in Documents", d and #d.list == 1 and d.list[1].group == "Vehicles", "")
  act("dealer:test-c") booked() T.ok("a dealer, at once", #my().cars == 0 and my().deals == 1, T.notices()) act("bring:gone") act("nonsense") T.ok("nonsense does nothing", V() == nil, "")
end)

-- ---------------------------------------------------------------- is there room? (free.lua, seen in the game on 2026-12-24: a car on top of a parked one)
local YOU, CAR = 900001, 900100                   -- you, and the first car that is made; parked ones are numbers from 900200 on
local lot                                        -- {at, cars = {number -> {x, y, z, seats, speed}}, people, made = {places}, deleted, turn, slide}
local function carPark(cars)                      -- a road that runs north along x = 0; places are 5 m east of it
  T.need("yard").stop("switched off") start() my().cars = {}
  lot = {at = {x = -8, y = 0, z = 0}, cars = cars or {}, people = {}, made = {}, deleted = 0, asked = 0}
  local answer = {["PLAYER::PLAYER_PED_ID"] = function() return YOU end, ["ENTITY::DOES_ENTITY_EXIST"] = function(e) return e == YOU or lot.cars[e] ~= nil or lot.people[e] ~= nil end, ["ENTITY::IS_ENTITY_DEAD"] = function() return false end,
    ["ENTITY::GET_ENTITY_COORDS"] = function(e) local p = e == YOU and lot.at or lot.cars[e] or lot.people[e] return {x = p.x, y = p.y, z = p.z} end, ["PED::GET_VEHICLE_PED_IS_USING"] = function(p) return p == YOU and lot.inside or nil end,
    ["ENTITY::GET_ENTITY_SPEED"] = function(e) return lot.cars[e] and lot.cars[e].speed or 0.0 end, ["VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS"] = function(e) return lot.cars[e].seats or 3 end, ["PATHFIND::IS_POINT_ON_ROAD"] = function() return false end,
    ["ENTITY::SET_ENTITY_COORDS"] = function(e, p) lot.sets = (lot.sets or 0) + 1 local c = lot.cars[e] c.x, c.y, c.z = p.x, p.y, p.z if lot.onto then local o = lot.onto lot.onto = nil lot.cars[900299] = {x = p.x + 1, y = p.y, z = p.z} lot.cars[900299].seats = o end end,
    ["ENTITY::SET_ENTITY_HEADING"] = function(e, h) lot.cars[e].h = h end, ["ENTITY::GET_ENTITY_HEADING"] = function(e) return lot.cars[e].h end, ["ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY"] = function() return true end,
    ["VEHICLE::GET_VEHICLE_BODY_HEALTH"] = function() return 1.0 end, ["VEHICLE::GET_VEHICLE_ENGINE_HEALTH"] = function() return 1.0 end, ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return 0 end, ["ENTITY::IS_ENTITY_ON_SCREEN"] = function() return true end,
    ["MISC::IS_POSITION_OCCUPIED"] = function(p) lot.asked = lot.asked + 1 if lot.far then return lot.far(p) end
      for _, c in pairs(lot.cars) do if math.abs(c.x - p.x) < 3 and math.abs(c.y - p.y) < 5 and math.abs(c.z - p.z) < 4 then return true end end return false end}
  local function native(name, ...) if answer[name] then return answer[name](...) end if name:find("^CLOCK::") then return vh.native(name, ...) end end
  for _, from in ipairs({"=yard", "=stand", "=free", "=stage"}) do local was = T.need("n", from) T.set("n", native, from) T.later(function() T.set("n", was, from) end) end
  T.fakeVh("road_near", function(p) if lot.noRoad then return nil end return {x = 0, y = p.y, z = 0}, 0 end)
  T.fakeVh("model_key", function() return 0xC3 end) T.fakeVh("find_model", function() return 1 end) T.fakeVh("spawn_vehicle", function(_, p, h) lot.made[#lot.made + 1] = {x = p.x, y = p.y, z = p.z} local e = CAR + #lot.made - 1 lot.cars[e] = {x = p.x, y = p.y, z = p.z, h = h} return e end)
  T.fakeVh("delete", function(e) lot.deleted = lot.deleted + 1 lot.cars[e] = nil return true end) T.fakeVh("release", function(e) lot.cars[e] = nil return true end)
  T.fakeVh("nearby_vehicles", function(_, most)     -- as the menu gives them: the nearest first, no more than asked for
    local l = {} for e in pairs(lot.cars) do if not lot.hidden or not lot.hidden[e] then l[#l + 1] = e end end
    local function d(e) return (lot.cars[e].x - lot.at.x) ^ 2 + (lot.cars[e].y - lot.at.y) ^ 2 end
    table.sort(l, function(a, b) if d(a) ~= d(b) then return d(a) < d(b) end return a < b end)
    while #l > (most or 16) do l[#l] = nil end return l
  end)
  T.fakeVh("nearby_people", function() local l = {} for e in pairs(lot.people) do l[#l + 1] = e end return l end)
  local turns, was = 0, math.random                 -- all round you, near and far, the same every time
  math.random = function(a, b) if a then return b and a or 1 end turns = turns + 1 return turns * .381966 % 1 end T.later(function() math.random = was end)
  T.later(function() T.need("yard").stop("switched off") end)      -- first of all, while the made-up cars can still be given back
  T.wait(60) T.need("mine")()                     -- free.lua looks once in a moment: the next one
end
local function row(from, to, step) local l = {} for i = 0, (to - from) // step do l[900200 + i] = {x = 5, y = from + i * step, z = 0} end return l end
local function gap(e) local least = 1e9 for k, c in pairs(lot.cars) do if k ~= e then least = math.min(least, math.sqrt((c.x - lot.cars[e].x) ^ 2 + (c.y - lot.cars[e].y) ^ 2)) end end return least end
local function stand(c) T.till(9000, function() return W() ~= nil and W().ready and W().car == c.id end) return W() end      -- it is made where it was left

T.case("each stands where it was left", function()
  carPark() local c, d = car({at = {x = 5, y = 60, z = 0, h = 0.3}}), car({id = "test-d", at = {x = 5, y = 66, z = 0, h = 0.3}, state = .5}) stand(c)
  T.till(5000, function() return #T.get("others", "=yard") == 1 and T.get("others", "=yard")[1].ready end)
  T.ok("both in one street, to the metre", W() and #T.get("others", "=yard") == 1 and #lot.made == 2 and math.abs(lot.cars[W().e].y - 60) < .1 and lot.cars[W().e].h == .3, #lot.made .. " made")
  local e = W().e lot.inside, lot.at = e, {x = 5, y = 60, z = 0} T.wait(1100) lot.cars[e].y = 90 lot.at = {x = 5, y = 90, z = 0} T.wait(1100) lot.inside = nil T.wait(1300)
  T.ok("you park it elsewhere: there it stays", c.at.y == 90 and math.abs(d.at.y - 66) < .1, tostring(c.at.y))
  lot.at = {x = 5, y = 1000, z = 0} T.wait(1300) T.ok("far away nothing is there", W() == nil and #T.get("others", "=yard") == 0 and c.at.y == 90, "")
  T.need("save")() T.set("who", nil) T.need("mine")() T.ok("the place is in the store", #my().cars == 2 and my().cars[1].at.y == 90, "") c = my().cars[1]
  T.emit("player_spawned", {}) lot.at = {x = 5, y = 170, z = 0} T.ok("and there it is after a load", stand(c) ~= nil and math.abs(lot.cars[W().e].y - 90) < .1, "")
end)
T.case("you come back before the old one is cleared away: that one is yours again", function()
  carPark() local back = 0 T.fakeVh("release", function() return true end) T.fakeVh("take_back", function(e) if not lot.cars[e] then return false, "gone" end back = back + 1 return true end)
  local c = car({at = {x = 5, y = 60, z = 0, h = 0.3}}) stand(c) local e = W().e
  lot.at = {x = 5, y = 1000, z = 0} T.till(1300, function() return W() == nil end) T.ok("far away: given back, and it still stands there", W() == nil and lot.cars[e] ~= nil, "")
  lot.at = {x = 5, y = 100, z = 0} stand(c) T.ok("back again: the same one, no second one beside it", W() ~= nil and W().e == e and #lot.made == 1 and back == 1, #lot.made .. " made, " .. back .. " taken back")
  lot.at = {x = 5, y = 1000, z = 0} T.till(1300, function() return W() == nil end) c.work = 9 T.till(1300, function() return next(T.need("let", "=yard")) == nil end) c.work = nil lot.at = {x = 5, y = 100, z = 0} T.wait(1100)
  T.ok("the workshop had it meanwhile: the old one is not taken back", back == 1, back .. " taken back") lot.cars[e] = nil
end)
T.case("its place is taken", function()
  carPark() local c = car({at = {x = 5, y = 60, z = 0, h = 0}}) lot.cars[900200] = {x = 5, y = 60.5, z = 0} T.mark() T.wait(1300)
  T.ok("it waits a while, without a word", W() == nil and #lot.made == 0 and T.notices() == "", T.notices()) T.get("tries", "=yard")[c.id] = 20 stand(c)
  T.ok("then as near as there is room", W() ~= nil and gap(W().e) >= 6 and math.abs(c.at.y - 60) <= 48 and T.told("somebody took the place"), W() and string.format("%.1f m", gap(W().e)) or T.notices())
  carPark(row(-240, 240, 6)) c = car({at = {x = 5, y = 60, z = 0, h = 0}}) T.wait(1100) T.get("tries", "=yard")[c.id] = 20 T.wait(1300) T.ok("no room at all: nothing is made, and it keeps its place", W() == nil and #lot.made == 0 and c.at.y == 60 and #my().cars == 1, #lot.made .. " made")
end)
T.case("not before your eyes, not in a mission, and one from an older store", function()
  carPark() T.fakeVh("world_to_screen", function() return .5, .5 end) local c = car({at = {x = 5, y = 60, z = 0, h = 0}}) T.set("fresh", 0, "=yard") T.wait(1300) T.ok("you look at the place: nothing appears", W() == nil, "")
  lot.at = {x = 5, y = -50, z = 0} T.ok("110 m off: there it is", stand(c) ~= nil, "")
  carPark() w.story = true T.fakeVh("mission", function() return w.story == true end) c = car({at = {x = 5, y = 60, z = 0, h = 0}}) T.wait(1300) T.ok("a mission: nothing is made", #lot.made == 0, #lot.made .. " made") w.story = false stand(c)
  w.story = true lot.at = {x = 5, y = 2000, z = 0} T.wait(1300) T.ok("nor taken away", W() ~= nil, "") w.story = false T.wait(1300) T.ok("afterwards it is", W() == nil and c.at.y == 60, "")
  carPark() c = car({at = false}) T.mark() T.wait(1300) T.ok("without a place: beside a road, and it says where", c.at ~= nil and T.told("waits beside a road in"), T.notices())
end)
T.case("what counts as taken", function()
  carPark() local free = T.need("H", "=yard").free local function at(x, y) T.wait(60) local ok, what = free.at({x = x, y = y, z = 0}) return ok and "free" or what end
  T.ok("an empty road", at(5, 30) == "free", at(5, 30)) lot.people[900300] = {x = 5, y = 31, z = 0} T.ok("somebody stands there", at(5, 30) == "somebody", at(5, 30)) T.ok("not where you stand", at(-8, 1) == "you", at(-8, 1))
  lot.cars[900200] = {x = 5, y = 58, z = 0} T.ok("8 m from a car", at(5, 50) == "free", at(5, 50)) lot.cars[900200].seats = 15 T.ok("8 m from a bus is too near", at(5, 50) == "a vehicle", at(5, 50))
  lot.cars[900200] = {x = 0, y = 50, z = 0, speed = 14.0} T.ok("one that drives past does not count", at(5, 50) == "free", at(5, 50)) lot.cars[900200] = {x = 5, y = 50, z = 9} T.ok("nor one on the bridge above", at(5, 50) == "free", at(5, 50))
  lot.asked = 0 at(5, 50) T.ok("the list is complete: the game is not asked", lot.asked == 0, lot.asked .. " times")
  for i = 1, 20 do lot.cars[900400 + i] = {x = -20 - i, y = 0, z = 0} end lot.far = function() return true end T.ok("many cars about: beyond the 16th the game is asked", at(5, 50) ~= "free" and lot.asked == 1, at(5, 50))
  lot.far = nil T.ok("and says it is free", at(5, 50) == "free", at(5, 50)) T.ok("but that is not sure", free.at({x = 5, y = 50, z = 0}, true) == false, "")
end)
T.case("a viewing in a full street", function()
  carPark() ad() T.need("yard").view(my().ads[1]) if not T.ok("on the map", V() ~= nil, T.notices()) then return end
  local place = {x = V().at.x, y = V().at.y, z = 0} lot.cars[900200] = {x = 5, y = place.y, z = 0} lot.at = {x = -8, y = place.y - 100, z = 0}
  T.till(9000, function() return W() ~= nil and W().ready end) T.ok("their place is taken: they stand a little further along", W() ~= nil and gap(W().e) >= 6 and math.abs(lot.made[1].y - place.y) <= 48, W() and string.format("%.1f m", gap(W().e)) or "no car")
  T.need("yard").stop("called off") carPark(row(-700, 700, 6)) ad() T.need("yard").view(my().ads[1]) place = V().at lot.at = {x = -8, y = place.y - 100, z = 0} T.wait(1500) T.ok("no place yet: nothing is made", W() == nil and V() ~= nil and V().noCar == nil, "")
  lot.at = {x = -8, y = place.y - 20, z = 0} T.wait(2500) T.ok("none until you are there: they wait without it, and the talk is the same", W() == nil and V() ~= nil and V().noCar == true and #lot.made == 0, "")
end)
-- The real one: real road, real cars. Outside the game there is no road, so only the game can answer.
T.case("a real car, where you left it", function()
  local Y, S, free = T.need("yard"), T.need("S"), T.need("H", "=yard").free T.set("who", nil) T.need("mine")() T.later(function() Y.stop("switched off") T.set("who", nil) vh.store.delete("car-trade.who_" .. string.format("%X", vh.model_key(S.me()) or 0)) end)
  local here = S.pos(S.me()) local road, degrees = vh.road_near({x = here.x + 60, y = here.y, z = here.z}) if not road then return T.skip("a real car, where you left it", "no road") end
  local h = math.rad(degrees or 0) local was = {x = road.x + math.cos(h) * 5, y = road.y + math.sin(h) * 5, z = road.z, h = h}
  T.set("fresh", vh.ticks() + 20000, "=yard") car({id = "real", state = 1, at = was}) T.mark() T.till(20000, function() return W() ~= nil and W().ready end)
  if not W() or not W().ready then return T.skip("a real car, where you left it", T.notices()) end
  T.game("a real car: within 1 m of where it was left", S.far(S.pos(W().e), was) < 1, string.format("%.2f m", S.far(S.pos(W().e), was)))
  local e = W().e local at, list, least = S.pos(e), vh.nearby_vehicles(120, 32), 1e9 for _, v in ipairs(list) do if v ~= e and S.there(v) then least = math.min(least, S.far(S.pos(v), at)) end end
  T.value("a real car: metres to the next one", string.format("%.1f, of %d cars nearby", least, #list)) T.game("a real car: not on or in another one", not free.under(e) and least > 3, string.format("%.1f m to the next car", least))
  local off = math.abs(math.deg((vh.native("ENTITY::GET_ENTITY_HEADING", e) - was.h + math.pi) % (2 * math.pi) - math.pi)) T.game("a real car: along the road", off <= 8 or off >= 172, string.format("%.1f degrees", off)) T.shot("a real car")
  -- what is the game's own answer worth? Asked for the place of a car that stands there, and for the air above it
  local other for _, v in ipairs(list) do if v ~= e and S.there(v) and vh.native("ENTITY::GET_ENTITY_SPEED", v) < .5 then other = S.pos(v) break end end
  if not other then return T.skip("a real car: does the game see parked cars", "none nearby") end
  local function ask(up) return vh.native("MISC::IS_POSITION_OCCUPIED", {x = other.x, y = other.y, z = other.z + up}, 2.5, false, true, true, false, false, nil, false) end
  T.game("a real car: the game says where a parked car stands, and that the air above it is empty", ask(1) == true and ask(25) == false, tostring(ask(1)) .. ", " .. tostring(ask(25)))
end)

-- An older save: its money, its clock, and a loading screen before it. what: the hour of the day it was made at.
local function load(cash, bank, hour)
  T.fake("DLC::GET_IS_LOADING_SCREEN_ACTIVE", true) T.wait(1200) T.purse(cash, bank) w.hour = hour T.fake("DLC::GET_IS_LOADING_SCREEN_ACTIVE", false) T.wait(9000)
  T.till(12000, function() return T.panel() ~= nil end) return T.panel()
end
T.case("the same car has the same faults elsewhere", function()
  start(20000, 100000) local a = ad({faults = {crash = true, stolen = true, tyres = true}}) T.mark() T.emit("car_facts_ask", {id = a.id}) T.wait(60)
  local n, v = T.sent("car_facts") T.ok("told in the words of Market apps", n == 1 and v.id == a.id and #v.faults == 2 and table.concat(v.faults, " "):find("frame") ~= nil, n .. "")
  T.mark() T.emit("car_facts_ask", {id = "nobody"}) T.emit("car_facts_ask", "x") T.wait(60) T.ok("nothing about one we do not know", T.sent("car_facts") == 0, "")
end)
T.case("an older save: undo it, pay for it, or neither", function()
  local R = T.need("receipts") local function empty() for i = #R.list, 1, -1 do R.list[i] = nil end end T.later(empty)
  start(20000, 100000) empty() T.wait(1100) w.hour = 13 T.wait(1100) local a = ad({faults = {engine = true}, known = {engine = true}}) T.need("H", "=yard").buy(a) T.wait(200)
  T.ok("written down with its price", #my().cars == 1 and #R.list == 1 and R.list[1].sum == 9000 and R.list[1].what == "Stanier", #R.list .. " entries") w.hour = 14 T.wait(7000)
  T.mark() local q = load(20000, 100000, 12) if not T.ok("asked, with the car and the sum", q and q.kind == "decide" and T.told("Stanier ($9,000)") and T.told("Bought since then: 1, $9,000") and #q.options == 2, T.notices()) then return end T.shot("an older save")
  T.answer(nil, "closed") T.wait(1500) T.ok("no answer: nothing changes", #my().cars == 1 and vh.cash() == 20000 and T.panel() == nil, "$" .. vh.cash())
  q = load(20000, 100000, 12) T.ok("asked again after the next load", q ~= nil, T.notices()) T.answer("pay") T.till(5000, function() return vh.cash() ~= 20000 end) T.wait(1000) T.ok("paid: the car stays", #my().cars == 1 and vh.cash() == 11000, "$" .. vh.cash())
  T.wait(6000) q = load(20000, 100000, 11) T.ok("and the save from before that: asked", q ~= nil, T.notices()) T.answer("undo") T.wait(300) T.ok("undone: no car, the money stays, the ad is back", #my().cars == 0 and vh.cash() == 20000 and not a.gone and #R.list == 0, #my().cars .. " cars, $" .. vh.cash())
end)
T.case("a clock set by hand is no load", function()
  local R = T.need("receipts") local function empty() for i = #R.list, 1, -1 do R.list[i] = nil end end T.later(empty)
  start(20000, 100000) empty() w.hour = 15 T.wait(1100) T.need("H", "=yard").buy(ad()) T.wait(7000) T.mark() w.hour = 9 T.wait(18000)
  T.ok("nothing is asked, nothing is taken", T.panel() == nil and #my().cars == 1 and #R.list == 1 and R.list[1].hand == true, T.notices())
end)
T.case("undone: the workshop, the expert, a sale", function()
  local R = T.need("receipts") local function empty() for i = #R.list, 1, -1 do R.list[i] = nil end end T.later(empty)
  local function undo() for _, e in ipairs(R.list) do e.open, e.unpaid = true, true end T.emit("purchases_answer", {how = "undo"}) T.wait(100) end
  start(20000, 100000) empty() local c = car({faults = {engine = true, gears = true}, known = {engine = true}}) T.need("lookOver")(c) T.need("fix")(c) T.wait(100) T.ok("both are written down", #R.list == 2 and c.work ~= nil and c.known.gears, #R.list .. " entries")
  c.work, c.state, c.faults, c.known = nil, 1, {}, {} undo() T.ok("as it was before the expert", c.faults.gears and c.known.engine and not c.known.gears and not c.looked and c.state == .8 and c.spent == 0 and c.work == nil, tostring(c.state))
  local deals = my().deals T.need("sell")(c, 3000, "a test") booked() T.ok("sold", #my().cars == 0 and #R.list == 1 and R.list[1].sum == -3000 and my().deals == deals + 1, #R.list .. " entries") undo()
  T.ok("undone: it is yours again, and no deal", #my().cars == 1 and my().cars[1].id == "test-c" and my().deals == deals and #R.list == 0, #my().cars .. " cars")
  T.need("sell")(my().cars[1], 3000, "a test") booked() car({id = "x1"}) car({id = "x2"}) T.mark() undo() T.ok("no room for it: it stays sold, and it says so", #my().cars == 2 and #R.list == 1 and T.told("Not undone: Stanier"), T.notices())
end)
T.case("in the game: what tells a load", function()             -- the load itself is done by hand: the log lines of "receipts" say what was seen
  local S = T.need("S")
  T.game("the loading screen can be asked for, and there is none", vh.native("DLC::GET_IS_LOADING_SCREEN_ACTIVE") == false and S.me() ~= nil, tostring(vh.native("DLC::GET_IS_LOADING_SCREEN_ACTIVE")))
  T.game("nor does the character change now", vh.native("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS") == false and S.me() ~= nil, tostring(vh.native("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS")))
  local a = S.minute() T.wait(4500) T.game("the clock of the game goes on", S.minute() > a, S.minute() - a .. " minutes")
end)
T.case("the purse: a full wallet, and the account of the other one", function()
  start(18000, 100000) local P, D, got = T.need("P"), T.need("DONE", "=purse"), {} D.trial = function(w, ok) got[#got + 1] = tostring(ok) end T.later(function() D.trial = nil end)
  T.ok("what does not fit goes into the account", P.into(3000, {kind = "trial"}) == nil and vh.cash() == 18000 and vh.bank() == 103000, vh.cash() .. ", " .. vh.bank()) booked() T.ok("and is told once", #got == 1 and got[1] == "true", table.concat(got, ","))
  local who, bank = "player_jason", 100000 T.fakeVh("model_name", function() return who, "ped" end)
  T.fakeVh("bank", function() return bank end) T.fakeVh("bank_take", function() return true, "" end) got = {}
  P.pay(50000, {kind = "trial"}) who, bank = "player_lucia", 777 T.emit("player_spawned", {}) T.wait(17000) T.ok("the other one is played: it waits", #got == 0, table.concat(got, ",")) who, bank = "player_jason", 50000 T.till(6000, function() return #got > 0 end) T.ok("back again: paid and there", #got == 1 and got[1] == "true", table.concat(got, ","))
end)

-- ---------------------------------------------------------------- the clock, where nobody had looked
T.case("the three days end while it is in the workshop", function()
  start(0, 100000) local c = car({state = .5, faults = {engine = true}, known = {engine = true}}) c.work, c.spent, c.due = 30, 2000, T.need("S").day()
  T.mark() T.wait(2500) T.ok("no dealer takes it out of the workshop: the repair is paid", #my().cars == 1 and c.work ~= nil and T.sent("income") == 0, #my().cars .. " cars, work " .. tostring(c.work))
  c.work = 1 T.wait(2500) booked() local n, i = T.sent("income")
  T.ok("ready first, then the dealer pays for a car that was put right", #my().cars == 0 and n == 1 and i.sum == 7200 and i.cost == 10000, "$" .. (i and i.sum or 0))
end)
T.case("a mission that runs over the three days", function()
  start(0, 100000) local c = car() c.due = T.need("S").day() + 1 T.wait(1200)
  w.story = true T.wait(1200) w.day = 14 T.wait(1300) T.ok("in a mission no dealer comes", #my().cars == 1, #my().cars .. " cars") T.ok("and nobody shows a car in a mission: it says so", T.need("yard").why() == "Not during a mission", tostring(T.need("yard").why())) w.story = false w.wanted = 2 T.ok("nor while the police are after you", T.need("yard").why() == "Not while the police are after you", tostring(T.need("yard").why())) w.wanted = 0 w.story = true
  T.mark() w.story = false T.wait(1300) T.ok("after it a day is left to sell it", #my().cars == 1 and c.due == T.need("S").day() + 1 and T.sent("income") == 0, #my().cars .. " cars, due in " .. c.due - T.need("S").day() .. " days")
  w.day = 15 T.wait(1300) booked() T.ok("then the three days are over", #my().cars == 0 and T.sent("income") == 1, #my().cars .. " cars")
end)
T.case("a long time away, a clock set back", function()
  start(0, 100000) local S = T.need("S") local c = car({state = 1}) car({id = "test-d", state = 1}) T.wait(1200)
  T.mark() w.day = 25 T.wait(1300) booked() T.wait(1300) booked() local n = T.sent("income")
  T.ok("two weeks away: each is sold once, for what the dealer pays", #my().cars == 0 and n == 2 and vh.cash() + vh.bank() == 100000 + 2 * 7200, n .. " sales, $" .. vh.cash() + vh.bank())
  c = car({state = 1}) c.due = S.day() + 3 w.day = 20 T.mark() T.wait(1300) T.ok("the clock went back five days: three days again, not eight", #my().cars == 1 and c.due == S.day() + 3, "due in " .. c.due - S.day() .. " days")
end)
local function host() return T.need("_ENV").vh end
T.case("the store is not written while nothing moves", function()      -- seen red with a minute's wait each (three and one writes); the short way keeps the test under its five minutes
  start(0, 100000) local count, lived, real = 0, 0, host().store.set
  host().store.set = function(k, v) if k == "lived" then lived = lived + 1 elseif tostring(k):find("^who_") then count = count + 1 end return real(k, v) end T.later(function() host().store.set = real end)
  local c = car() c.at = {x = w.real.x + 5000, y = w.real.y, z = w.real.z, h = 0} T.set("moved", false) T.set("kept", 59) T.wait(1300)
  T.ok("a car that only stands there: the minute brings nothing to write", count == 0, count .. " writes")
  c.work = 500 T.set("kept", 58) T.wait(2300) T.ok("in the workshop the time that is left is kept", count == 1, count .. " writes")
  T.set("lived", 0) T.set("livedKept", 0) for _ = 1, 3 do T.need("livedTick")() end
  T.ok("a minute of play: counted three times, written once", T.need("lived") == 60 and lived == 1, T.need("lived") .. " s, " .. lived .. " writes")
end)
-- the last one: it switches the part off and on
T.case("switched off: the minutes of play are kept", function()
  start() T.set("lived", 1380) T.part("car-trade", false) T.ok("the end of the part writes them", vh.store.get("car-trade.lived") == 1380, tostring(vh.store.get("car-trade.lived"))) T.part("car-trade", true) T.wait(1500)
  T.ok("they are there again", T.need("lived") >= 1380 and T.need("lived") < 2400, tostring(T.need("lived")))
end)
