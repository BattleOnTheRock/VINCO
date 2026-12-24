-- Test of Market apps (docs/mod-tests.md): the rules by numbers, the money by what the account shows, and the cars with stand-ins, so
-- nothing is spawned, nobody drives and the player's money is not touched. What only the game can show is in the report of the part.
local H = T.need("H")
local C, B, Y, F, G, K, L, S = H.cars, H.book, H.yard, H.forecourt, H.gavel, H.conch, H.larder, H.S
local EACH = {"cars", "book", "yard", "forecourt", "gavel", "conch", "larder", "stage"}
local w                                          -- the world: me, at, sits, day, hour, minute, mission, wanted, cars = {number -> {x, y, z, h, body, engine, gone, dead}}
local calls = {}
local PED, SELLER = 900001, 900002

local function clear(t) for k in pairs(t) do t[k] = nil end end
local function answers()                         -- made-up people and cars may not come near a real native, so all of them are answered here
  return {
    ["PLAYER::PLAYER_PED_ID"] = function() return PED end,
    ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return w.wanted end,
    ["ENTITY::DOES_ENTITY_EXIST"] = function(e) return e == PED or e == SELLER and not w.sellerGone or w.cars[e] ~= nil and not w.cars[e].gone end,
    ["ENTITY::IS_ENTITY_DEAD"] = function(e) return w.cars[e] ~= nil and w.cars[e].dead == true end,
    ["ENTITY::GET_ENTITY_COORDS"] = function(e) local c = w.cars[e] or e == PED and w.sits and w.cars[w.sits] or e == SELLER and w.home or w.at return {x = c.x, y = c.y, z = c.z} end,
    ["ENTITY::GET_ENTITY_HEADING"] = function(e) return w.cars[e] and w.cars[e].h or 0.0 end,
    ["ENTITY::GET_ENTITY_SPEED"] = function() return 0.0 end,
    ["ENTITY::IS_ENTITY_ON_SCREEN"] = function() return false end,
    ["PED::GET_VEHICLE_PED_IS_USING"] = function(p) return p == PED and w.sits or nil end,
    ["VEHICLE::GET_VEHICLE_BODY_HEALTH"] = function(e) return w.cars[e].body end,
    ["VEHICLE::GET_VEHICLE_ENGINE_HEALTH"] = function(e) return w.cars[e].engine end,
    ["VEHICLE::SET_VEHICLE_BODY_HEALTH"] = function(e, v) w.cars[e].body = v end,
    ["VEHICLE::SET_VEHICLE_ENGINE_HEALTH"] = function(e, v) w.cars[e].engine = v end,
    ["VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED"] = function() return 60.0 end,
    ["HUD::IS_WAYPOINT_ACTIVE"] = function() return w.way ~= nil end,
    ["MAP::_GET_WAYPOINT_COORDS"] = function() return w.way end,
    ["PED::IS_PED_USING_SCENARIO_HASH"] = function() return true end,
    ["TASK::TASK_LEAVE_ANY_VEHICLE"] = function() w.sits = nil end,
    ["_UNNAMED::_GET_VEHICLE_CUSTOMIZATION_VALUE_BY_KEY"] = function(_, key) return w.paint and w.paint[key] or key end,
    ["CLOCK::GET_CLOCK_YEAR"] = function() return 2026 end, ["CLOCK::GET_CLOCK_MONTH"] = function() return 5 end,
    ["CLOCK::GET_CLOCK_DAY_OF_MONTH"] = function() return w.day end, ["CLOCK::GET_CLOCK_HOURS"] = function() return 12 end, ["CLOCK::GET_CLOCK_MINUTES"] = function() return 0 end,
  }
end
local function count(name) return #(calls[name] or {}) end
local function begin(wallet, bank)
  w = {at = {x = 0.0, y = 0.0, z = 5.0}, day = 10, wanted = 0, cars = {}, made = 0, released = 0, prompts = {}, bag = {}}
  calls = {}
  local answer = answers()
  local function native(name, ...)
    calls[name] = calls[name] or {}
    table.insert(calls[name], {...})
    if answer[name] then return answer[name](...) end
  end
  for _, from in ipairs({"=yard", "=larder", "=stage"}) do
    local was = T.need("n", from)
    T.set("n", native, from)
    T.later(function() T.set("n", was, from) end)
  end
  local was = H.n
  H.n = native
  T.later(function() H.n = was end)
  T.keep(H.cfg)
  local cfg = H.cfg
  cfg.rider, cfg.news, cfg.outbid, cfg.stays, cfg.paint = true, true, true, false, false
  T.fakeVh("mission", function() return w.mission == true end)
  T.fakeVh("paused", function() return false end)
  T.fakeVh("road_near", function(p) if w.noRoad then return nil end return {x = p.x, y = p.y, z = 5.0}, 90 end)      -- the lane looks west
  T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("find_model", function(name) if w.unknown then return nil end return vh.joaat(tostring(name)) end)
  T.fakeVh("model_key", function(e) return w.cars[e] and w.cars[e].key or 1 end)
  T.fakeVh("model_name", function() return "Street car (street)" end)
  T.fakeVh("spawn_vehicle", function(key, at, h)
    if w.refuse then return nil end
    w.made = w.made + 1
    local e = 900100 + w.made
    w.cars[e] = {key = key, x = at.x, y = at.y, z = at.z, h = h, body = 1.0, engine = 1.0, parts = {[1] = true, [2] = true, [70 + w.made] = true}}
    w.last = e
    return e
  end)
  T.fakeVh("spawn_ped", function(_, at) w.home = at return SELLER end)
  T.fakeVh("spawn_object", function(_, at) if w.refuse then return nil end w.made = w.made + 1 w.cars[900500 + w.made] = {x = at.x, y = at.y, z = at.z} w.box = 900500 + w.made return w.box end)
  T.fakeVh("vehicle_parts", function(e) local l = {} for id in pairs(w.cars[e].parts) do l[#l + 1] = id end table.sort(l) return l, true end)
  T.fakeVh("add_part", function(e, id) w.cars[e].parts[id] = true return true end)
  T.fakeVh("remove_part", function(e, id) w.cars[e].parts[id] = nil return true end)
  T.fakeVh("release", function(e) w.released = w.released + 1 if w.cars[e] and w.sits ~= e then w.cars[e].gone = true end return true end)
  T.fakeVh("delete", function(e) if w.cars[e] then w.cars[e].gone = true end return true end)
  T.fakeVh("marker_add_for", function() return vh.marker_add({x = 0, y = 0, z = 0}, "friendly") end)
  T.fakeVh("prompt", function(o) local id = #w.prompts + 1 w.prompts[id] = o return id end)
  T.fakeVh("note_close", function(id) if w.prompts[id] then w.prompts[id] = false end end)
  T.fakeVh("talk", function(o) w.talk = o return 1 end)
  T.fakeVh("street", function() return "Test St", nil, "Test Beach", "Test County" end)
  T.fakeVh("give_item", function(hash, much) if w.full then return false, "full" end w.bag[hash] = (w.bag[hash] or 0) + much return true end)
  T.fakeVh("goods", function(g) if w.noGoods then return nil, "reading" end return g == "food" and {{hash = 0x69BC5388, name = "Water"}, {hash = 0x084E4017, name = "Meal"}} or {{hash = 0xA059B91C, name = "Gauze"}} end)
  local function empty()
    T.set("out", nil, "=yard") T.set("making", false, "=yard") T.set("shown", nil, "=forecourt") T.set("trade", nil, "=forecourt")
    T.set("deal", false, "=book") T.set("late", nil, "=book") T.set("nextGive", 0, "=book") T.set("known", nil, "=larder") T.set("at", nil, "=larder")
    S.clear("test", "stay")
    clear(Y.cars) clear(T.need("owed", "=book")) clear(T.need("due", "=book")) clear(G.state.list)
    G.state.past, G.state.ban, G.state.scrap = nil, nil, nil
    local st = L.state
    clear(st.orders) clear(st.kept) st.plan, st.pass, st.last = nil, nil, nil
    local list = T.need("basket", "=larder") clear(list.kitchen) clear(list.bag)
    local coin = K.data
    coin.price, coin.units, coin.spent, coin.orders, coin.next, coin.news, coin.hist, coin.days = 40.0, 0, 0, {}, H.live() + 1e6, nil, {40.0}, {40.0}
  end
  T.set("econAt", -1e9)
  empty()
  T.later(empty)
  T.set("rateDay", S.day(), "=forecourt") G.state.day = S.day() T.set("lastDay", S.day())
  T.set("used", {day = S.day(), list = C.offers(S.day())}, "=forecourt")
  T.purse(wallet or 100000, bank or 3000000)
  T.mark()
end
local function played(seconds) T.set("live", H.live() + seconds) end
local function page(app, path) return (T.phone(app, path or "")) end
local function item(app, path, text) for _, i in ipairs(page(app, path)) do if type(i) == "table" and i.text and i.text:find(text, 1, true) then return i end end end
local function use(app, path, text, by)          -- presses it; answers why it is grey
  local i = item(app, path, text)
  if not i then error("the app has no \"" .. text .. "\" on /" .. path, 2) end
  if i.why then return i.why end
  i.on(by or 0)
end
local function settled() T.till(6000, function() return not B.busy() end) T.wait(100) end
local function walletAndBank() local a, b = T.purse() return a + b end
local function press(text) for i = #w.prompts, 1, -1 do local p = w.prompts[i] if p and p.text:find(text, 1, true) then p.on_use() return true end end return false end
local function own(model, more)                  -- a car of yours in the store
  local r = C.get(model)
  local car = {id = Y.newId(), model = model, name = r.name, state = 100, miles = 0, paid = r.price, day = S.day()}
  for k, v in pairs(more or {}) do car[k] = v end
  return Y.add(car)
end
local function stands() T.till(3000, function() return Y.out() ~= nil end) return Y.out() end

-- ------------------------------------------------------------------------------------------------ the cars and their prices
T.case("the list of cars and one rule for the prices", function()
  local bad, seen = {}, {}
  for _, r in ipairs(C.list) do
    if seen[r.model] or r.price < 100 or r.price > 2000000 or r.mph < 10 or r.mph > 260 then bad[#bad + 1] = r.model end
    seen[r.model] = true
  end
  T.ok("more than 150 cars in twelve classes", #C.list > 150 and #C.classes == 12, #C.list .. " cars, " .. #C.classes .. " classes")
  T.ok("each once, with a sensible price", #bad == 0, table.concat(bad, ", "))
  local r = C.get("sultan")
  T.near("base x speed squared x grade", r.price, C.rounded(24000 * (140 / 120) ^ 2 * 1.1), 0)
  local fresh, old = C.value({model = "sultan"}), C.value({model = "sultan", state = 50, miles = 100000})
  T.near("driven off the yard it is worth 85 %", fresh / r.price, 0.85, 0.02)
  T.near("half worn with 100,000 miles: 46 %", old / r.price, 0.575 * 0.8, 0.02)
  T.near("a tired engine takes 16 % off", C.value({model = "sultan", faults = {"engine"}}) / fresh, 0.84, 0.02)
  local a, b = C.offers(4711), C.offers(4711)
  local same = #a == 8
  for i, o in ipairs(a) do same = same and o.model == b[i].model and o.price == b[i].price and o.floor <= o.price end
  T.ok("the same offers for the same day", same, #a .. " offers")
  local n, sum, cost = 0, 0, 0                   -- somebody who knows everything, bargains to the end and sells on
  for day = 1, 300 do
    for _, o in ipairs(C.offers(day)) do
      local p = o.floor
      for _, id in ipairs(o.faults) do p = p * (1 - C.fault(id).off) end
      sum, cost, n = sum + C.value({model = o.model, miles = o.miles}) * 0.76 - p - C.repair(o), cost + p, n + 1
    end
    if day % 30 == 0 then T.wait(50) end
  end
  T.ok("buying, repairing and selling to the dealer brings nothing on average", sum < 0, string.format("%.1f %% of the price", sum / cost * 100))
end)

-- ------------------------------------------------------------------------------------------------ money
T.case("a new car: paid once, yours when the account shows it", function()
  begin(1000, 200000)
  local r = C.get("sultan")
  T.ok("the shop shows it", item("forecourt", "c:every", "Sultan").right == H.money(r.price) and item("forecourt", "new", "Everyday cars") ~= nil, H.money(r.price))
  use("forecourt", "n:sultan", "Buy for")
  T.ok("not twice in one go", use("forecourt", "n:sultan", "Buy for") == "One moment, the bank is busy" or #Y.cars == 1, tostring(#Y.cars))
  settled()
  T.ok("one car, one price, out of the account", #Y.cars == 1 and T.purse() == 1000 and select(2, T.purse()) == 200000 - r.price, "$" .. select(2, T.purse()))
  T.ok("it comes in three minutes", Y.whyNot(Y.cars[1]) == "It comes in 3 min", tostring(Y.whyNot(Y.cars[1])))
  local _, letter = T.sent("mail")
  T.ok("a letter about it", letter and letter.app == "market.forecourt", letter and letter.app)
  played(200) F.tick()
  T.ok("then it is told", T.told("Sultan is ready") and Y.whyNot(Y.cars[1]) == nil, T.notices())
  T.purse(4000, 100)
  T.ok("not without the money", use("forecourt", "n:blista2", "Buy for") == "Not enough money", tostring(item("forecourt", "n:blista2", "Buy for").why))
  T.purse(20000, 100)
  T.ok("above $5,000 the wallet does not count", use("forecourt", "n:blista2", "Buy for") == "Not enough money" and T.purse() == 20000, "$" .. T.purse())
  T.mark() use("forecourt", "n:bmx", "Buy for")
  T.ok("a bicycle comes out of the wallet", #Y.cars == 2 and T.purse() == 20000 - C.get("bmx").price, "$" .. T.purse())
  T.ok("shopping: Economy takes its tax", T.sent("untaxed") == 0, T.effects())
  local n, e = T.sent("expense") T.ok("and it knows that it was a car", n == 1 and e.kind == "car" and e.sum == C.get("bmx").price, n .. " expenses")
  w.unknown = true
  T.ok("a car this game does not have is not sold", use("forecourt", "n:bmx", "Buy for") == "This game does not know that car", "")
  w.unknown, w.mission = nil, true
  T.ok("no shop during a mission", use("forecourt", "n:bmx", "Buy for") == "Not during a mission", "")
end)

T.case("a load in the middle of a payment", function()
  begin(0, 200000)
  local r, bank, asked = C.get("sultan"), 200000, 0
  T.fakeVh("bank", function() return bank end)
  T.fakeVh("bank_take", function() asked = asked + 1 return true, "asked" end)
  use("forecourt", "n:sultan", "Buy for") T.wait(1200)
  T.ok("asked for, not yours yet", asked == 1 and #Y.cars == 0 and B.busy(), asked .. " asked, " .. #Y.cars .. " cars")
  local own = T.need("_ENV").vh                  -- the functions as this part has them
  local stored = own.store.get("deal", false)
  T.ok("the order lies in the store", type(stored) == "table" and stored.car.model == "sultan", type(stored))
  local second = load(own.read_file("book.lua"), "=book2")()(own, H)      -- the mod starts anew and finds the order
  second.DONE.car = function(d, ok) w.second = {d, ok} end
  bank = 200000 - r.price
  second.tick(vh.ticks())
  T.ok("after a restart it goes on, without a second payment", w.second and w.second[2] == true and w.second[1].car.model == "sultan" and asked == 1, asked .. " asked")
  T.emit("player_spawned", {}) T.wait(1200)
  T.ok("booked before the load: yours, once", #Y.cars == 1 and not B.busy() and asked == 1, #Y.cars .. " cars")
  B.tick(vh.ticks()) B.tick(vh.ticks())
  T.ok("and it stays one", #Y.cars == 1 and asked == 1, #Y.cars .. " cars")
  bank = 200000
  use("forecourt", "n:sultan", "Buy for") T.emit("player_spawned", {}) T.wait(100)
  bank = 200000 - r.price + 700                  -- another save with another account
  T.wait(1200)
  T.ok("another sum does not count after a load", #Y.cars == 1 and B.busy(), #Y.cars .. " cars")
  bank = 200000 T.set("till", vh.ticks() - 1, "=book") T.wait(1200)
  T.ok("a save from before the payment: no car, no money gone", #Y.cars == 1 and not B.busy() and asked == 2 and T.told("did not book"), T.notices())
  use("forecourt", "n:sultan", "Buy for") T.set("till", vh.ticks() - 1, "=book") T.wait(1200)
  bank = 200000 - r.price
  local back = B.owed() T.wait(1200)
  T.ok("booked after it was given up: it goes back to you", B.owed() + (T.purse()) >= back and T.need("late", "=book") == nil and #Y.cars == 1, "$" .. B.owed())
end)

T.case("money for you is kept until it is there", function()
  begin(100, 5000)
  B.give(300, {text = "small"}) B.give(12000, {text = "large", kind = "sale"}) B.give(50, {text = "free", free = true})
  T.ok("all of it is written down", B.owed() == 12350, "$" .. B.owed())
  w.mission = true B.tick(vh.ticks() + 60000)
  T.ok("nothing moves during a mission", B.owed() == 12350 and T.purse() == 100, "$" .. T.purse())
  w.mission = nil
  for i = 1, 12 do B.tick(vh.ticks() + i * 20000) T.wait(60) end
  T.ok("small sums into the wallet, large ones into the account, each once", B.owed() == 0 and T.purse() == 450 and select(2, T.purse()) == 17000, T.purse() .. " and " .. select(2, T.purse()))
  local n, inc = T.sent("income")
  T.ok("Economy hears of each sale", n == 2 and inc.kind == "sale" and T.sent("untaxed") == 1, n .. " incomes, " .. T.sent("untaxed") .. " untaxed")
  T.fakeVh("cash_add", function() return false, "full" end)
  B.give(200, {text = "full"}) for i = 1, 6 do B.tick(vh.ticks() + 400000 + i * 20000) T.wait(60) end
  T.ok("a full wallet: into the account", B.owed() == 0 and select(2, T.purse()) == 17200, "$" .. select(2, T.purse()))
end)

T.case("instalments", function()
  begin(20000, 100000)
  local r = C.get("sultan")
  local down, each = F.plan(r.price, 10)
  T.near("20 % at once", down, r.price * 0.2, 1)
  T.near("the rest and 6 % for ten days", each * 10, (r.price - down) * 1.06, 10)
  use("forecourt", "n:sultan", " a day") settled()
  local car = Y.cars[1]
  T.ok("only the first part is taken", car and walletAndBank() == 120000 - down and car.loan.n == 10, "$" .. walletAndBank())
  w.day = 11 F.day(S.day()) T.wait(1200)
  T.ok("one a day", car.loan.n == 9 and walletAndBank() == 120000 - down - each, car.loan.n .. " to go")
  F.day(S.day()) T.wait(1200)
  T.ok("not twice a day", car.loan.n == 9, car.loan.n .. " to go")
  T.mark() T.emit("economy", {score = 760, owe = 0}) T.wait(100) w.day = 12 F.day(S.day()) T.wait(300)
  local n, bill = T.sent("bill")
  T.ok("with Economy it is a bill", n == 1 and bill.amount == each and car.loan.n == 8 and walletAndBank() == 120000 - down - each, n .. " bills")
  T.ok("a good score is cheaper", select(2, F.plan(r.price, 10)) < each, "")
  T.emit("economy", {score = 760, late = true}) T.wait(100)
  T.ok("no loan with late bills", F.noLoan(20000) == "Not with late bills", tostring(F.noLoan(20000)))
  T.set("econAt", -1e9) T.purse(0, 0) T.mark()
  for day = 13, 15 do w.day = day F.day(S.day()) T.wait(1100) played(700) T.wait(1200) end
  T.ok("three missed: the car goes, the debt too", #Y.cars == 0 and T.told("fetched back") and #B.due() == 0 and T.sent("mail") == 3, #Y.cars .. " cars, " .. T.sent("mail") .. " letters")
end)

-- ------------------------------------------------------------------------------------------------ cars in the world
T.case("your car comes, one at a time, with its parts", function()
  begin(1000, 0)
  local a, b = own("sultan"), own("bison", {state = 60, faults = {"engine"}})
  T.ok("the first time it is free", Y.fee(a) == 0 and Y.bring(a, Y.fee(a)) == nil, tostring(Y.whyNot(a)))
  local o = stands()
  local e = w.cars[w.last]
  T.near("degrees became radians", e.h, math.pi / 2, 0.001)
  local far = math.sqrt(e.x ^ 2 + e.y ^ 2)
  T.ok("25 to 60 m from you", far > 20 and far < 66, string.format("%.0f m", far))
  T.wait(1700)
  T.ok("its parts are written down", a.parts and #a.parts == 3 and a.due == true, a.parts and #a.parts)
  T.ok("it stands here already", Y.whyNot(a) == "It stands right here", tostring(Y.whyNot(a)))
  local mine = table.concat(a.parts, ",")
  T.ok("the next one costs nothing the first time and takes its place", Y.bring(b, 0) == nil and T.till(3000, function() return Y.stands(b) end) and w.cars[900101].gone == true, "")
  T.near("worn: the body at 60 %", w.cars[w.last].body, 0.6, 0.01)
  T.near("a tired engine is felt", w.cars[w.last].engine, 0.42, 0.01)
  T.purse(1000, 0) T.ok("called again: $25", Y.bring(a, Y.fee(a)) == nil and T.till(3000, function() return Y.stands(a) end) and T.purse() == 975, "$" .. T.purse())
  local parts = vh.vehicle_parts and {} for id in pairs(w.cars[w.last].parts) do parts[#parts + 1] = id end table.sort(parts)
  T.ok("the same parts as before, and no others", table.concat(parts, ",") == mine, table.concat(parts, ",") .. " / " .. mine)
  w.sits = w.last w.cars[w.last].x = w.cars[w.last].x + 100 T.wait(1100)
  T.near("the miles count at the wheel", a.miles, 100 / 1609.344, 0.03)
  w.cars[w.last].body = 0.7 T.wait(1100)
  T.near("a dent lowers the condition", a.state, 70, 1)
  T.ok("not away from under you", Y.bring(b, 0) == "Leave the car you sit in first", "")
  w.at = {x = w.cars[w.last].x, y = w.cars[w.last].y, z = 5.0} w.sits = nil T.wait(1100)
  T.near("the place is kept when you get out", a.at.x, w.at.x, 0.1)
  w.at = {x = 5000.0, y = 0.0, z = 5.0} T.wait(1200)
  T.ok("far away it is given back, and stays yours", Y.out() == nil and w.cars[w.last].gone and #Y.cars == 2 and a.due == false, tostring(a.due))
  w.wanted = 2 T.ok("not with the police after you", Y.whyNot(a) == "Not while the police are after you", "") w.wanted = 0
  w.noRoad = true T.ok("no road", Y.bring(a, 0) == "There is no road close enough", "") w.noRoad = nil
  w.refuse = true T.purse(1000, 0) Y.bring(a, 25) T.wait(1200)
  T.ok("spawning is off: it says so and costs nothing", Y.out() == nil and T.told("experimental spawning") and T.purse() == 1000, "$" .. T.purse())
end)

T.case("where you left it, and at the waypoint", function()
  begin(1000, 0)
  local a = own("sultan")
  w.way = {x = 900.0, y = 0.0, z = 0.0}
  T.ok("at the waypoint", Y.bring(a, 0, true) == nil and Y.out() == nil and a.due == true, tostring(a.due))
  T.wait(1100) T.ok("not before you come near", Y.out() == nil, "")
  w.at = {x = 800.0, y = 0.0, z = 5.0} T.wait(1300)
  T.ok("there it stands", stands() ~= nil and math.abs(w.cars[w.last].x - 900) < 5, tostring(w.last))
  T.mark() T.emit("places_ask", {}) T.wait(100)
  local _, p = T.sent("places")
  T.ok("Map markers knows its place", p and p.from == "My cars" and #p.list == 1, p and p.from)
  H.cfg.stays = true
  w.at = {x = 5000.0, y = 0.0, z = 5.0} T.wait(1300)
  T.ok("left far behind", Y.out() == nil and a.due == true, tostring(a.due))
  local made = w.made w.at = {x = 830.0, y = 0.0, z = 5.0} T.wait(1300)
  T.ok("and it waits there when you come back", stands() ~= nil and w.made == made + 1 and math.abs(w.cars[w.last].x - 900) < 5, "")
  w.cars[w.last].gone = true T.emit("player_spawned", {}) T.wait(1200)
  T.ok("after a load it is made again at its place", T.till(4000, function() return Y.out() ~= nil and not w.cars[w.last].gone end) and math.abs(w.cars[w.last].x - 900) < 5 and #Y.cars == 1, #Y.cars .. " cars")
  w.cars[w.last].dead = true T.wait(1200)
  T.ok("a wreck stays yours", a.wreck == true and Y.whyNot(a) == "It has to be put right first" and T.told("is a wreck"), T.notices())
  T.purse(0, 100000) use("forecourt", "m:" .. a.id, "Have it put right") settled()
  T.ok("the workshop puts it right", a.wreck == nil and a.state == 100 and select(2, T.purse()) < 100000, "$" .. select(2, T.purse()))
  H.cfg.stays = false
  T.set("live", H.live() + 200) T.mark() T.press("Bring my car here") T.wait(1300)
  T.ok("the row of the page brings it", Y.out() ~= nil, T.notices())
  H.cfg.paint, w.sits = true, 900900 w.cars[900900] = {key = 5, x = 0, y = 0, z = 5, h = 0, body = 1, engine = 1, parts = {}}
  w.paint = {[vh.joaat("paint1_colour")] = 777}
  local list = Y.paintOf(900900)
  T.ok("the paint of the car you sit in", #list == 1 and list[1] == 777, #list)
end)

-- ------------------------------------------------------------------------------------------------ used cars
local function used(model, faults)
  local price = C.value({model = model, state = 70, miles = 50000}, {})
  local o = {id = "x1", model = model, name = C.get(model).name, state = 70, miles = 50000, seller = "Otis", faults = faults, hints = {faults[1]}, price = price, floor = price * 0.9}
  T.set("used", {day = S.day(), list = {o}}, "=forecourt")
  return o
end
T.case("a used car: look, drive, bargain, buy", function()
  begin(50000, 100000)
  local o = used("sultan", {"engine", "frame"})
  T.ok("the seller says something", item("forecourt", "u:x1", "It runs a little rough") ~= nil, "")
  use("forecourt", "u:x1", "Have it shown to me")
  T.ok("seller and car are there", stands() ~= nil and Y.viewing(o) and #T.need("people", "=stage") == 1, #T.need("people", "=stage"))
  T.wait(100) press("Look the car over")
  T.ok("the bent frame shows", o.known.frame and not o.known.engine and math.abs(F.priceOf(o) - o.price * 0.82) <= 25, "$" .. F.priceOf(o))
  press("Talk to Otis") T.ok("the seller has four answers for you", w.talk and #w.talk.options == 4, w.talk and #w.talk.options)
  w.talk.on_answer("drive")
  w.sits = w.last T.wait(1100)
  local home = {x = w.cars[w.last].x, y = w.cars[w.last].y}
  T.ok("the line at the top", tostring(T.task("market.test")):find("Test drive", 1, true) ~= nil, tostring(T.task("market.test")))
  for i = 1, 6 do w.cars[w.last].x = home.x + i * 100 T.wait(1000) end
  T.ok("the engine is felt on the road", o.known.engine and o.driven, "")
  T.ok("600 m off nobody is kept waiting at the road", #T.need("people", "=stage") == 0 and Y.out() ~= nil, #T.need("people", "=stage"))
  w.cars[w.last].x = home.x w.sits, w.at = nil, {x = home.x, y = home.y, z = 5.0} T.wait(1200)
  T.ok("brought back", Y.out() and Y.out().test == nil and T.told("Back in one piece") and #T.need("people", "=stage") == 1, T.notices())
  local price = F.priceOf(o)
  use("forecourt", "u:x1", "Bargain")
  T.near("half of the way down", F.priceOf(o), price * 0.95, 60)
  use("forecourt", "u:x1", "Bargain")
  T.near("the last word", F.priceOf(o), price * 0.90, 60)
  local last, had = F.priceOf(o), walletAndBank()
  use("forecourt", "u:x1", "Buy for") settled()
  T.ok("bought for that, and it stays where it stands", #Y.cars == 1 and walletAndBank() == had - last and Y.stands(Y.cars[1]) and w.made == 1, "$" .. had - walletAndBank())
  T.ok("the seller goes, its faults come with it", #T.need("people", "=stage") == 0 and #Y.cars[1].faults == 2 and F.offer("x1") == nil, #Y.cars[1].faults)
  T.ok("a dealer gives less", F.dealer(Y.cars[1]) < last, "$" .. F.dealer(Y.cars[1]))
  local before = walletAndBank() use("forecourt", "m:" .. Y.cars[1].id, "To a dealer") T.wait(3500)
  T.ok("sold: the car is gone, the money there", #Y.cars == 0 and walletAndBank() > before and Y.out() == nil, "$" .. walletAndBank() - before)
end)

T.case("a used car: too much bargaining, kept, or walked away from", function()
  begin(50000, 100000)
  local o = used("sultan", {})
  o.asked = 2 T.need("haggle", "=forecourt")(o)
  T.ok("the third time it is over", o.gone and T.told("has had enough") and page("forecourt", "u:x1")[1].text == "That car is sold.", T.notices())
  o = used("sultan", {"engine"}) use("forecourt", "u:x1", "Have it shown to me") stands() T.mark()
  w.at = {x = 400.0, y = 0.0, z = 5.0} T.wait(1200)
  T.ok("you leave: the seller drives home", Y.out() == nil and T.told("has driven home") and not o.gone, T.notices())
  use("forecourt", "u:x1", "Have it shown to me") stands() w.sits = w.last T.wait(1100) T.mark()
  w.cars[w.last].x = w.cars[w.last].x + 900 played(300) T.wait(1200)
  local n, deed = T.sent("deed")
  T.ok("kept: a theft that somebody saw", n == 1 and deed.what == "theft" and deed.seen == "witness" and o.gone, n .. " deeds")
  T.ok("no stars from us, and it is not your car", w.wanted == 0 and #Y.cars == 0, "")
  w.sits, w.mission = nil, true
  T.ok("nobody comes during a mission", Y.view(o, "Otis", {}) == "Not during a mission", "")
end)

T.case("the offers of Car trade", function()
  begin(50000, 100000)
  T.set("askedAt", -1e9, "=forecourt") T.mark() page("forecourt", "used") T.wait(100)
  T.ok("it is asked", T.sent("car_wanted") == 1, T.sent("car_wanted") .. " times")
  T.emit("car_offers", {list = {{id = 7, model = "bison", name = "Bison", price = 9000, state = 80, note = "One owner", seller = "Kim"}, 5, {id = 8}, {model = "x"}}}) T.wait(100)
  T.ok("its offers are shown, nonsense is not", item("forecourt", "used", "Bison") ~= nil and #page("forecourt", "used") == 2, #page("forecourt", "used"))
  use("forecourt", "u:t7", "Buy for") settled() T.wait(100)
  local n, taken = T.sent("car_taken")
  T.ok("bought there, and it is told", #Y.cars == 1 and n == 1 and taken.id == 7, n .. " times")
end)

-- ------------------------------------------------------------------------------------------------ the auction
T.case("the auction is decided by what the others would pay", function()
  begin(0, 2000000)
  local d = H.dice(4242)
  local wrong, sold, sum, won, longest = 0, 0, 0, 0, 0
  T.fakeVh("note", function() return true end)
  T.fakeVh("phone_badge", function() end)
  for i = 1, 240 do
    local r = C.pick(d, {every = 1, muscle = 1, classic = 1, sport = 1})
    local now = H.live()
    local l = G.make(d, {model = r.model, name = r.name, state = 80, miles = 30000}, now + 300)
    clear(G.state.list) G.state.list[1] = l
    local top = 0
    for _, b in ipairs(l.bidders) do top = math.max(top, b.limit) end
    local mine = i % 2 == 0 and math.max(l.start, math.floor(l.value * (0.7 + d() * 0.4))) or 0
    if mine > 0 then G.offerBid(l, mine) end
    local was = {} for k, b in ipairs(l.bidders) do was[k] = b.limit end
    local t = 0
    while not l.over and t < 3000 do t = t + 1 now = now + 1 T.set("live", now) G.step(l, now) end
    longest = math.max(longest, t)
    for k, b in ipairs(l.bidders) do if b.limit ~= was[k] then wrong = wrong + 1 end end
    if l.who == -1 then won = won + 1 if top > mine + l.step or l.high > mine then wrong = wrong + 1 end
    elseif mine > top + l.step or l.high > top or l.bidders[l.who].limit < top - 3 * l.step then wrong = wrong + 1 end
    if l.high >= l.reserve then sold, sum = sold + 1, sum + l.high / l.value end
    clear(T.need("due", "=book")) clear(Y.cars)
    if i % 20 == 0 then T.wait(50) end
  end
  T.ok("240 lots: always to whoever would pay the most", wrong == 0, wrong .. " against the rule, " .. won .. " won")
  T.ok("nobody bids for ever", longest < 1500, longest .. " s")
  T.near("a lot brings about nine tenths of its worth", sum / sold, 0.9, 0.06)
  T.value("auction: price by worth", sum / sold)
end)

local function lot(limits, more)
  local l = {no = 500, model = "sultan", name = "Sultan", state = 80, miles = 1000, faults = {}, value = 20000, start = 7000, step = 500, reserve = 0, high = 0, who = 0, bids = 0, ends = H.live() + 100, bidders = {}}
  for i, v in ipairs(limits) do l.bidders[i] = {name = "Paddle " .. i, limit = v, habit = "early", next = 0} end
  for k, v in pairs(more or {}) do l[k] = v end
  clear(G.state.list) G.state.list[1] = l
  return l
end
local function toEnd(l) for _ = 1, 600 do if l.over then break end T.set("live", H.live() + 1) G.step(l, H.live()) end end
T.case("bidding, winning and paying once", function()
  begin(0, 50000)
  local l = lot({9000, 8000})
  T.ok("less than the next bid is no bid", G.offerBid(l, 6000) == "The next bid is $7,000", "")
  use("gavel", "l:500", "Bid $7,000")
  T.ok("you lead, nothing is paid yet", l.who == -1 and l.high == 7000 and select(2, T.purse()) == 50000, "$" .. select(2, T.purse()))
  T.set("live", H.live() + 1) G.step(l, H.live())
  T.ok("outbid, and told so", l.who == 1 and T.told("You were outbid: Sultan"), T.notices())
  T.ok("no bid without the money", G.offerBid(l, 60000) == "Not enough money for all your bids", "")
  T.ok("up to $15,000 for me", G.offerBid(l, 15000) == nil and l.max == 15000, "")
  l.ends = H.live() + 5 G.step(l, H.live() + 1)
  toEnd(l)
  T.ok("a late bid gives everybody more time", l.ends > H.live() - 40, "")
  T.ok("won for one step above the second", l.over and l.who == -1 and l.high <= 9500 and l.high >= 9000, "$" .. l.high)
  T.wait(1200) settled()
  T.ok("paid once, the car is yours", #Y.cars == 1 and select(2, T.purse()) == 50000 - l.high and #B.due() == 0, "$" .. 50000 - select(2, T.purse()))
  T.wait(1200) T.ok("not again later", select(2, T.purse()) == 50000 - l.high and #Y.cars == 1, "")
  l = lot({8000}) G.offerBid(l, 12000) T.purse(0, 10) toEnd(l) T.wait(1200)
  T.ok("won without the money: ten minutes to get it", #B.due() == 1 and #Y.cars == 1, #B.due())
  played(700) T.wait(1200)
  T.ok("then it goes to somebody else, and no bids today", #B.due() == 0 and #Y.cars == 1 and T.told("was not paid"), T.notices())
  T.purse(0, 90000) l = lot({8000}) T.ok("banned until tomorrow", tostring(G.offerBid(l, 9000)):find("Tomorrow") ~= nil, "") w.day = 11 T.ok("and then not", G.offerBid(l, 9000) == nil, "")
  l = lot({9000}, {reserve = 14000}) G.offerBid(l, 12000) toEnd(l)
  T.ok("below the reserve nobody gets it", l.over and #B.due() == 0 and T.told("was withdrawn"), T.notices())
  l = lot({9000}, {reserve = 14000}) G.offerBid(l, 16000) toEnd(l)
  T.ok("who would give the reserve pays the reserve", l.high == 14000 and l.who == -1, "$" .. l.high)
end)

T.case("what Car care tells of your car", function()
  begin(0, 1000) clear(G.state.list)
  local car, key = own("sultan"), tostring(T.need("_ENV").vh.find_model("sultan"))
  local function tells(km, crashes, services) T.emit("car_life", {key = key, km = km, crashes = crashes, services = services, worth = .8, model = "Sultan"}) T.wait(60) end
  local clean = C.value(car) T.ok("nobody tells anything: the price as ever", clean == C.value({model = "sultan", state = 100, miles = 0}), "$" .. clean)
  tells(300, 4, 0) T.ok("what was before you bought it does not count", C.value(car) == clean and car.life.before.crashes == 4, "$" .. C.value(car))
  Y.bring(car, 0) stands() tells(310, 7, 0) T.ok("three crashes: 9 % less", C.value(car) == C.rounded(clean / 1 * .91) or math.abs(C.value(car) / clean - .91) < .02, C.value(car) / clean)
  T.ok("the page says why", item("forecourt", "m:" .. car.id, "What it went through counts: 3 crashes: 9 % less.") ~= nil, "") T.ok("and the auction", tostring(item("gavel", "sell", "Sultan").sub):find("3 crashes: 9 % less", 1, true) ~= nil, tostring(item("gavel", "sell", "Sultan").sub))
  tells(470, 4, 2) T.ok("looked after: 3 % more", math.abs(C.value(car) / clean - 1.03) < .02, C.value(car) / clean)
  tells(900, 40, 0) T.ok("23 % less at the most", math.abs(C.value(car) / clean - .77) < .02, C.value(car) / clean)
  G.offer(car) local l = G.state.list[1] T.ok("the bidders know it", l and l.past and l.value < clean * .8, l and tostring(l.past) .. ", $" .. l.value) clear(G.state.list) car.lot = nil
  T.emit("car_life", 5) T.emit("car_life", {km = 3}) T.wait(60) T.ok("nonsense breaks nothing", car.life.crashes == 36, tostring(car.life.crashes))
end)

T.case("no money for nothing with a car", function()
  begin(0, 1000)
  local car = own("cheetah2", {paid = 70000, state = 90, miles = 60000}) T.ok("a classic from a seller of Car trade: the dealer pays no more than it cost", F.dealer(car) < 70000 and C.value(car) > 200000, "$" .. F.dealer(car))
  G.offer(car) local l, top = G.state.list[#G.state.list], 0 for _, b in ipairs(l.bidders) do top = math.max(top, b.limit) end T.ok("and the bidders hardly more", top * .95 <= 70000 * 1.05, "$" .. top) clear(G.state.list) car.lot = nil
  local d, gain, cost = H.dice(5), 0, 0
  for day = 1, 200 do for _, o in ipairs(C.offers(day)) do local p = o.floor local one = {model = o.model, state = 100, miles = o.miles, paid = p, spent = C.repair(o)} gain = math.max(gain, C.dealer(one) - p - one.spent) end end
  T.ok("bargained down, put right and to the dealer: never a gain", gain <= 0, "$" .. gain)
  local low = 9 for i = 1, 300 do local lot = G.make(d, {model = "sultan", name = "Sultan", state = 80, miles = 1000}, 1) low = math.min(low, lot.reserve - C.dealer({model = "sultan", state = 80, miles = 1000})) end
  T.ok("won at the auction and sold to the dealer: neither", low >= 0, "$" .. low)
  local S = T.need("S") local was = S.wage S.wage = function(v) return v / 2 end T.later(function() S.wage = was end)
  w.cars[900801] = {key = vh.joaat("emerus"), x = 0, y = 0, z = 5, h = 0, body = 1, engine = 1, parts = {}} w.sits = 900801 G.state.scrap = nil G.state.scrapLive = nil G.scrap() S.wage = was
  T.ok("a car for parts: half while the money is balanced", G.state.list[#G.state.list].value == 1450, tostring(G.state.list[#G.state.list].value)) G.state.scrap = S.day() - 1 w.sits = 900801 T.ok("and no second one after a day slept away", G.scrapWhy() == "One a day, not more", tostring(G.scrapWhy())) w.sits, G.state.scrap, G.state.scrapLive = nil, nil, nil clear(G.state.list)
end)

T.case("a day at the auction, and selling there", function()
  begin(0, 1000)
  G.state.day = -1 G.day(S.day())
  local n, ordered = #G.state.list, true
  for i = 2, n do ordered = ordered and G.state.list[i].ends > G.state.list[i - 1].ends end
  T.ok("three to six lots, one after the other", n >= 3 and n <= 6 and ordered, n .. " lots")
  G.day(S.day()) T.ok("once a day", #G.state.list == n, #G.state.list .. " lots")
  clear(G.state.list)
  local car = own("sultan") Y.bring(car, 0) stands()
  use("gavel", "sell", "Sultan")
  local l = G.state.list[1]
  T.ok("your car is at the auction, not on the road", car.lot == true and Y.out() == nil and l and l.mine == car.id, "")
  T.ok("you cannot bid for it, call it or sell it twice", G.offerBid(l, 9e5) == "It is your own car" and Y.whyNot(car) == "It stands at the auction house" and G.offer(car) == "It stands at the auction house", "")
  toEnd(l) T.wait(3500)
  T.ok("sold: you get 95 % of the bid", #Y.cars == 0 and walletAndBank() == 1000 + math.floor(l.high * 0.95), "$" .. walletAndBank() - 1000 .. " of $" .. l.high)
  local _, inc = T.sent("income") T.ok("a sale for Economy", inc and inc.kind == "sale", inc and inc.kind)
  car = own("sultan") T.set("reserve", 3, "=gavel") T.later(function() T.set("reserve", 1, "=gavel") end) G.offer(car) l = G.state.list[1]
  for _, b in ipairs(l.bidders) do b.limit = l.start end toEnd(l)
  T.ok("below your reserve it comes back", #Y.cars == 1 and car.lot == nil and T.told("back in store"), T.notices())
  T.set("reserve", 1, "=gavel") T.purse(0, 1000) T.mark()
  T.ok("without a car nothing to give away", G.scrapWhy() == "Sit in the car first", "")
  w.cars[900800] = {key = vh.joaat("emerus"), x = 0, y = 0, z = 5, h = 0, body = 1, engine = 1, parts = {}} w.sits = 900800
  T.ok("a car of the street goes as parts", G.scrap() == nil and w.sits == nil, "") l = G.state.list[1] toEnd(l) T.wait(2500)
  _, inc = T.sent("income")
  T.ok("$2,500 at the most, and it is dirty money", l.high <= 2610 and inc and inc.kind == "dirty" and T.purse() <= 2500 and T.purse() > 0, "$" .. T.purse())
  w.sits = 900800 T.ok("one a day", G.scrapWhy() == "One a day, not more", "")
end)

-- ------------------------------------------------------------------------------------------------ the coin
T.case("the coin: 10,000 days of six plans, all lose", function()
  local up, n = 0, 0                             -- the step itself: over all dice the middle is exactly 1
  for a = 0, 9 do for b = 0, 9 do for _, news in ipairs({0.5, 0.0}) do for j = 0, 4 do for _, side in ipairs({0.25, 0.75}) do
    local r, at = {(a + 0.5) / 10, (b + 0.5) / 10, news, (j + 0.5) / 5, side}, 0
    up, n = up + K.move(function() at = at + 1 return r[at] end), n + 1
  end end end end end
  T.near("up as much as down", up / n, 1, 1e-9)
  local STEPS = 61
  local function plan(name, act) return {name = name, act = act, stake = 0, back = 0} end
  local function buy(s, p, t) s.units, s.p, s.at, s.stake = K.unitsFor(1000, p), p, t, s.stake + 1000 end
  local function sell(s, p) s.back, s.units = s.back + K.dollarsFor(s.units, p), nil end
  local plans = {
    plan("every day", function(s, p, t) if not s.units then buy(s, p, t) elseif t - s.at >= STEPS then sell(s, p) end end),
    plan("ten days", function(s, p, t) if not s.units then buy(s, p, t) elseif t - s.at >= STEPS * 10 then sell(s, p) end end),
    plan("with the wave", function(s, p, t, avg) if not s.units then if p > avg * 1.02 then buy(s, p, t) end elseif p < avg then sell(s, p) end end),
    plan("in the dips", function(s, p, t, avg) if not s.units then if p < avg * 0.95 then buy(s, p, t) end elseif p > avg then sell(s, p) end end),
    plan("after good news", function(s, p, t, _, news) if not s.units then if news and news > 1 then buy(s, p, t) end elseif t - s.at >= 10 then sell(s, p) end end),
    plan("5 % up or 20 % down", function(s, p, t) if not s.units then buy(s, p, t) elseif p >= s.p * 1.05 or p <= s.p * 0.8 then sell(s, p) end end),
  }
  local r, p, avg, low, high, folds = H.dice(101), 40.0, 40.0, 40.0, 40.0, 0
  for day = 1, 10000 do
    for i = 1, STEPS do
      local by, news = K.move(r)
      p = p * by
      local f = K.fold(p)
      if f then p, avg, folds = p * f, avg * f, folds + 1 for _, s in ipairs(plans) do if s.units then s.units, s.p = math.floor(s.units / f), s.p * f end end end
      avg = avg + (p - avg) / 60
      for _, s in ipairs(plans) do s.act(s, p, (day - 1) * STEPS + i, avg, news and by) end
      low, high = math.min(low, p), math.max(high, p)
    end
    if day % 100 == 0 then T.wait(1) end
  end
  for _, s in ipairs(plans) do
    if s.units then sell(s, p) end
    local gain = (s.back / s.stake - 1) * 100
    T.value("coin, " .. s.name .. ", %", gain)
    T.ok(s.name .. ": loses in the long run", gain < -0.5 and gain > -8, string.format("%.2f %% of $%d", gain, s.stake))
  end
  T.ok("the price stays readable", low >= 3.4 and high <= 4600, string.format("$%.2f to $%.2f, %d times folded", low, high, folds))
end)

T.case("buying and selling the coin", function()
  begin(10000, 100000)
  local c = K.data
  use("conch", "", "Buy ")                       -- $500
  local units = c.units
  T.ok("$500 out of the wallet, 1.5 % less in coins", T.purse() == 9500 and units == math.floor(500 * 0.985 / 40 * 1000), units .. " thousandths")
  T.ok("a deposit, no shopping", T.sent("untaxed") == 1 and select(2, T.sent("untaxed")).amount == -500, "")
  T.ok("up to nothing: too little", K.buy(0.01) ~= nil and c.units == units, "")
  local why = K.buy(25000) settled()
  T.ok("$25,000 out of the account", why == nil and select(2, T.purse()) == 75000 and T.purse() == 9500 and c.units == units + math.floor(25000 * 0.985 / 40 * 1000), "$" .. select(2, T.purse()))
  local all, had = c.units, walletAndBank() T.mark()
  use("conch", "sell", "All of them") T.wait(3500)
  T.near("at once sold again: both fees are gone", walletAndBank() - had, 25500 * 0.985 * 0.985, 3)
  T.ok("no coins left, none sold twice", c.units == 0 and c.spent == 0 and K.sell(all) == "Too little to sell" and T.sent("income") == 0, c.units)
  c.price, c.units = 3.5, 12345 T.need("fold", "=conch")()
  T.ok("ten old ones become one, worth the same", c.price == 35.0 and c.units == 1234 and T.told("Ten old Conches"), c.units)
  c.price = 5000.0 T.need("fold", "=conch")()
  T.ok("and one becomes ten", c.price == 500.0 and c.units == 12340, c.units)
end)

T.case("limit orders and news of the coin", function()
  begin(10000, 0)
  local c = K.data
  local orders = T.need("orders", "=conch")
  use("conch", "orders", "Buy at") use("conch", "orders", "I want to", 1)
  T.ok("nothing to sell yet", use("conch", "orders", "Sell all at") == "You hold none", "") use("conch", "orders", "I want to", 1)
  local at = c.orders[1].at
  T.near("5 % below", at, 38, 0.001)
  orders() T.ok("not yet, and nothing is paid", #c.orders == 1 and T.purse() == 10000, "$" .. T.purse())
  c.price = 30.0 orders()
  T.ok("bought at the price of that moment", #c.orders == 0 and T.purse() == 9500 and c.units == K.unitsFor(500, 30.0), c.units)
  K.order("sell", 33, c.units) c.price = 34.0 orders() T.wait(1500)
  T.ok("and sold", c.units == 0 and T.purse() == 9500 + K.dollarsFor(K.unitsFor(500, 30.0), 34.0), "$" .. T.purse())
  T.purse(0, 0) K.order("buy", 50, 1000) orders()
  T.ok("without money it falls through, no debt", #c.orders == 0 and c.units == 0 and T.told("fell through"), T.notices())
  for _ = 1, 6 do c.last = K.order("buy", 1, 100) end
  T.ok("five are the most", #c.orders == 5 and c.last == "Five orders are the most", #c.orders)
  T.emit("headlines", {list = {{text = "A race closes the bridge"}}}) T.wait(100)
  c.units, c.orders = 1000, {}
  local was = math.random
  local rolls = {0.5, 0.5, 0.0, 1.0, 0.9}      -- no wave, news, 15 %, down
  math.random = function(a) if a then return 1 end return table.remove(rolls, 1) or 0.5 end
  T.later(function() math.random = was end)
  c.price = 40.0 K.step() math.random = was
  T.near("the news and the fall come in one step", c.price, 34, 0.01)
  T.ok("it is told, with what the city talks about", T.told("After the news: A race closes the bridge") and T.told("loses 15 %"), T.notices())
  c.next = H.live() - 1 local steps = #c.hist K.tick() K.tick()
  T.ok("one step every two minutes", #c.hist == steps + 1 and c.next == H.live() + 120, #c.hist - steps)
end)

-- ------------------------------------------------------------------------------------------------ groceries
local function kitchen(on) T.set("needs", function() return on end, "=larder") end
local function shop(id, goods) for name, much in pairs(goods) do for _ = 1, much do use("larder", "s:" .. id, name, 1) end end end
T.case("groceries for the kitchen", function()
  begin(500, 0)
  local was = T.need("needs", "=larder") T.later(function() T.set("needs", was, "=larder") end)
  kitchen(false) shop("kitchen", {Eggs = 2, Rice = 1})
  T.ok("without the part Needs nothing is sold", use("larder", "s:kitchen", "Order") == "Switch on the part Needs, it keeps the kitchen", "")
  kitchen(true) use("larder", "s:kitchen", "Order")
  T.ok("$11 and $6 for the way", T.purse() == 500 - 17 and #L.state.orders == 1, "$" .. 500 - T.purse())
  L.tick(vh.ticks()) T.ok("packed first", T.sent("groceries") == 0 and #L.state.orders == 1, "")
  T.emit("player_spawned", {}) T.wait(100) played(160) L.tick(vh.ticks()) L.tick(vh.ticks()) T.wait(100)
  local n, v = T.sent("groceries")
  T.ok("in the kitchen, once, also over a load", n == 1 and v.where == "home" and #v.list == 2 and v.list[1].id == "eggs" and v.list[1].n == 2 and #L.state.orders == 0, n .. " times")
  T.ok("ordered again with one choice", use("larder", "", "The last one") == nil and T.purse() == 500 - 34, "$" .. T.purse())
  shop("kitchen", {Shrimp = 6}) use("larder", "s:kitchen", "Keep this basket")
  T.ok("free from $60 on, and kept", select(3, L.sums({shrimp = 6})) == 0 and #L.state.kept == 1, "")
  use("larder", "", "Free delivery for seven days")
  T.ok("the pass: no way to pay, 5 % off", select(2, L.sums({eggs = 5})) == 19 and select(3, L.sums({eggs = 5})) == 0, select(2, L.sums({eggs = 5})))
  w.day = 17 T.ok("for seven days", select(3, L.sums({eggs = 5})) == 6, "")
end)

T.case("things for the bag: with a driver, or a box", function()
  begin(500, 0)
  T.ok("only what the game knows is on the shelf", item("larder", "s:bag", "Water") ~= nil and item("larder", "s:bag", "Coffee") == nil, "")
  shop("bag", {Water = 3, Gauze = 1}) use("larder", "s:bag", "Order")
  local paid = 500 - T.purse()
  T.ok("$24 and $6 for the way", paid == 30, "$" .. paid)
  w.sits = 900800 w.cars[900800] = {key = 1, x = 0, y = 0, z = 5, h = 0, body = 1, engine = 1, parts = {}} played(160) L.tick(vh.ticks())
  T.ok("nobody comes while you drive", T.sent("service_ask") == 0, "") w.sits = nil
  L.tick(vh.ticks()) T.wait(100)
  local n, ask = T.sent("service_ask")
  T.ok("a driver is asked for", n == 1 and ask.kind == "delivery" and ask.from == "market", n .. " times")
  T.emit("service_state", {id = ask.id, state = "coming"}) T.wait(1700)
  T.ok("on the road, no box", L.state.orders[1].state == "coming" and w.box == nil, L.state.orders[1].state)
  T.emit("service_state", {id = ask.id, state = "here"}) T.wait(100)
  T.ok("take it", press("Take your shopping") and w.bag[0x69BC5388] == 3 and w.bag[0xA059B91C] == 1 and #L.state.orders == 0, tostring(w.bag[0x69BC5388]))
  T.wait(100) T.ok("the driver may go, nothing twice", T.sent("service_done") == 1 and not press("Take your shopping") and T.purse() == 470, "$" .. T.purse())
  shop("bag", {Water = 2}) use("larder", "s:bag", "Order") played(160) L.tick(vh.ticks()) T.wait(1900)
  T.ok("nobody answers: a box beside you", w.box ~= nil and T.told("stands beside you") and L.state.orders[1].state == "box", T.notices())
  w.at = {x = 300.0, y = 0.0, z = 5.0} L.tick(vh.ticks())
  T.ok("you walk off: it comes again", #L.state.orders == 1 and L.state.orders[1].state == "packing" and w.cars[w.box].gone, L.state.orders[1].state)
  played(100) H.cfg.rider = false L.tick(vh.ticks()) T.wait(300) w.full = true local had = T.purse() press("Take your shopping") T.wait(1500)
  T.ok("what the bag refuses is paid back", T.purse() == had + 4 and #L.state.orders == 0, "$" .. T.purse() - had)
  w.noGoods = true T.set("known", nil, "=larder") shop("kitchen", {}) T.need("basket", "=larder").bag.water = 1
  T.ok("nothing is sold while the list is still read", use("larder", "s:bag", "Order") == "The game's list of goods is still being read", "")
end)

T.case("a standing order", function()
  begin(500, 0)
  local was = T.need("needs", "=larder") T.later(function() T.set("needs", was, "=larder") end)
  kitchen(true) shop("kitchen", {Rice = 2})
  T.set("every", 1, "=larder") use("larder", "plan:kitchen", "Start it")
  L.tick(vh.ticks()) T.ok("not on the first day", T.purse() == 500, "")
  w.day = 11 L.tick(vh.ticks()) L.tick(vh.ticks())
  T.ok("the next day, once", T.purse() == 500 - 12 and #L.state.orders == 1, "$" .. 500 - T.purse())
  T.purse(0, 0) w.day = 12 L.tick(vh.ticks()) L.tick(vh.ticks())
  T.ok("without money it is left out, no debt", #L.state.orders == 1 and T.told("was left out: Not enough money"), T.notices())
  use("larder", "plan", "End the order") w.day = 13 T.purse(500, 0) L.tick(vh.ticks()) T.ok("ended", T.purse() == 500 and L.state.plan == nil, "")
end)

-- ------------------------------------------------------------------------------------------------ the phone
T.case("every page of the four apps", function()
  begin(5000, 500000)
  G.state.day = -1 G.day(S.day())
  own("sultan", {loan = {each = 500, n = 4, from = 1}}) own("bison", {state = 40, faults = {"tank"}, at = {x = 1, y = 1, z = 1, h = 0}}) own("banshee", {wreck = true})
  K.data.units = 5000 K.order("sell", 90, 100) K.data.news = {text = "Something happened", by = -7.2}
  L.state.last = {shop = "kitchen", list = {eggs = 1}} L.state.orders[1] = {no = 1, shop = "bag", list = {water = 1}, sum = 4, state = "packing", ready = H.live() + 60}
  local long, pages, items = {}, 0, 0
  for _, app in ipairs({"forecourt", "gavel", "conch", "larder"}) do
    local seen, list = {[""] = true}, {""}
    while #list > 0 do
      local path = table.remove(list)
      local p = page(app, path)
      pages = pages + 1
      if #p > 80 or #p.title > 40 then long[#long + 1] = app .. "/" .. path .. ": " .. #p .. " items" end
      for _, i in ipairs(p) do
        if type(i) == "table" then
          items = items + 1
          if #(i.text or "") > (i.kind == "text" and 600 or 70) or #(i.sub or "") > 90 or #tostring(i.right or "") > 40 or i.fields and #i.fields > 8 or i.points and #i.points > 60 then long[#long + 1] = app .. "/" .. path .. ": " .. tostring(i.text) end
          if i.open and not seen[i.open] then seen[i.open] = true list[#list + 1] = i.open end
        end
      end
    end
    T.wait(50)
  end
  T.ok("all open, and nothing is too long", pages > 180 and #long == 0, pages .. " pages, " .. items .. " items; " .. table.concat(long, "; "):sub(1, 300))
  T.ok("the pages that are gone say so", page("forecourt", "m:99999")[1].text == "That car is not yours any more." and page("gavel", "l:99999")[1].text == "That lot is over.", "")
  T.value("cars in the list", #C.list)
end)
