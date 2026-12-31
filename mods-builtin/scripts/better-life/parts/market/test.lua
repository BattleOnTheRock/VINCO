-- Test of Market apps (docs/mod-tests.md): the rules by numbers, the money by what the account shows, and the cars with stand-ins, so
-- nothing is spawned, nobody drives and the player's money is not touched. What only the game can show is in the report of the part.
local H = T.need("H")
local C, B, Y, F, G, K, L, S = H.cars, H.book, H.yard, H.forecourt, H.gavel, H.conch, H.larder, H.S
local EACH = {"cars", "book", "yard", "forecourt", "gavel", "conch", "larder", "stage", "free", "faces", "show", "lost", "stand", "tracker"}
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
    ["ENTITY::SET_ENTITY_COORDS"] = function(e, p) local c = w.cars[e] if c then c.x, c.y, c.z = p.x, p.y, p.z end end,
    ["ENTITY::SET_ENTITY_HEADING"] = function(e, h) if w.cars[e] then w.cars[e].h = h end end,
    ["ENTITY::GET_ENTITY_SUBMERGED_LEVEL"] = function(e) return w.cars[e] and w.cars[e].wet or 0.0 end,
    ["ENTITY::GET_ENTITY_SPEED"] = function() return 0.0 end,
    ["ENTITY::IS_ENTITY_ON_SCREEN"] = function() return false end,
    ["PED::GET_VEHICLE_PED_IS_USING"] = function(p) return p == PED and w.sits or nil end,
    ["VEHICLE::GET_VEHICLE_BODY_HEALTH"] = function(e) return w.cars[e].body end,
    ["VEHICLE::GET_VEHICLE_ENGINE_HEALTH"] = function(e) return w.cars[e].engine end,
    ["VEHICLE::SET_VEHICLE_BODY_HEALTH"] = function(e, v) w.cars[e].body = v end,
    ["VEHICLE::SET_VEHICLE_ENGINE_HEALTH"] = function(e, v) w.cars[e].engine = math.max(0, 5 * v - 4) end,
    ["VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED"] = function() return 60.0 end,
    ["MISC::IS_POSITION_OCCUPIED"] = function(p) for _, c in pairs(w.cars) do if not c.gone and math.abs(c.x - p.x) < 5 and math.abs(c.y - p.y) < 5 then return true end end return false end,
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
  for i = #T.need("live", "=yard"), 1, -1 do Y.putAway(T.need("live", "=yard")[i], "a test") end      -- in the game: your own cars, while they are still real
  w = {at = {x = 0.0, y = 0.0, z = 5.0}, day = 10, wanted = 0, cars = {}, made = 0, released = 0, prompts = {}, bag = {}}
  calls = {}
  local answer = answers()
  local function native(name, ...)
    calls[name] = calls[name] or {}
    table.insert(calls[name], {...})
    if answer[name] then return answer[name](...) end
  end
  for _, from in ipairs({"=yard", "=larder", "=stage", "=free", "=stand"}) do
    local was = T.need("n", from)
    T.set("n", native, from)
    T.later(function() T.set("n", was, from) end)
  end
  local was = H.n
  H.n = native
  T.later(function() H.n = was end)
  T.keep(H.cfg)
  local cfg = H.cfg
  cfg.rider, cfg.news, cfg.outbid, cfg.show, cfg.theft, cfg.paint, cfg.people, cfg.wreck = true, true, true, false, true, false, true, true
  H.locked = nil
  T.fakeVh("mission", function() return w.mission == true end)
  T.fakeVh("paused", function() return false end)
  T.fakeVh("car_mine", function() return true end)            -- the cars of this test are numbers, the menu wants real ones
  T.fakeVh("road_near", function(p) if w.noRoad then return nil end return {x = p.x, y = p.y, z = 5.0}, 90 end)      -- the lane looks west
  T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("nearby_people", function() return {} end)
  T.fakeVh("nearby_vehicles", function(_, most)     -- the nearest first, as the menu gives them
    local l = {}
    for e, c in pairs(w.cars) do if not c.gone then l[#l + 1] = {e, (c.x - w.at.x) ^ 2 + (c.y - w.at.y) ^ 2} end end
    table.sort(l, function(a, b) if a[2] ~= b[2] then return a[2] < b[2] end return a[1] < b[1] end)
    local out = {} for i = 1, math.min(#l, most or 16) do if l[i][2] < 120 ^ 2 then out[i] = l[i][1] end end
    return out
  end)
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
  T.fakeVh("adopt", function() return true end)
  T.fakeVh("marker_add_for", function() return vh.marker_add({x = 0, y = 0, z = 0}, "friendly") end)
  T.fakeVh("prompt", function(o) local id = #w.prompts + 1 w.prompts[id] = o return id end)
  T.fakeVh("note_close", function(id) if w.prompts[id] then w.prompts[id] = false end end)
  T.fakeVh("talk", function(o) w.talk = o return 1 end)
  T.fakeVh("street", function() return "Test St", nil, "Test Beach", "Test County" end)
  T.fakeVh("give_item", function(hash, much) if w.full then return false, "full" end w.bag[hash] = (w.bag[hash] or 0) + much return true end)
  T.fakeVh("goods", function(g) if w.noGoods then return nil, "reading" end return g == "food" and {{hash = 0x69BC5388, name = "Water"}, {hash = 0x084E4017, name = "Meal"}} or {{hash = 0xA059B91C, name = "Gauze"}} end)
  local function empty()
    T.set("out", nil, "=show") T.set("making", false, "=show") T.set("making", false, "=yard") clear(T.need("live", "=yard")) T.set("waits", {}, "=yard") T.set("noSpawn", -1e9, "=yard") T.set("saidSpawn", false, "=yard") T.set("fresh", 0, "=yard")
    T.set("known", {}, "=lost") T.set("homes", {}, "=lost") T.set("gangs", {}, "=lost") T.set("answered", nil, "=lost") T.set("askedAt", vh.ticks() + 1e9, "=lost") T.set("roadAt", -1e9, "=lost") T.set("rollAt", 1e12, "=lost") T.set("shown", nil, "=forecourt") T.set("trade", nil, "=forecourt")
    T.set("deal", false, "=book") T.set("late", nil, "=book") T.set("nextGive", 0, "=book") T.set("known", nil, "=larder") T.set("at", nil, "=larder")
    S.clear("test", "stay")
    clear(Y.cars) clear(T.need("owed", "=book")) clear(T.need("due", "=book")) clear(G.state.list)
    G.state.past, G.state.ban, G.state.scrap = nil, nil, nil
    local st = L.state
    clear(st.orders) clear(st.kept) st.plan, st.pass, st.last = nil, nil, nil
    clear(H.faces.mem) clear(st.tips)
    local list = T.need("basket", "=larder") clear(list.kitchen) clear(list.bag)
    local coin = K.data
    coin.price, coin.units, coin.spent, coin.orders, coin.own, coin.next, coin.news, coin.hist, coin.days = 40.0, nil, nil, nil, {}, H.live() + 1e6, nil, {40.0}, {40.0}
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
local function stands() T.till(3000, function() return Y.out() ~= nil end) return Y.out() end      -- somebody shows you one
local function here(car) T.till(4000, function() local o = Y.of(car) return o ~= nil and o.set end) return Y.of(car) end      -- one of yours is made
local function at(x, y) return {x = x, y = y or 0.0, z = 5.0, h = 0.0} end
local function go(x, y) w.at = {x = x, y = y or 0.0, z = 5.0} end
local function parked(model, more) more = more or {} more.at = more.at or at(30.0) local c = own(model, more) here(c) return c end
-- What Economy sends while you are on foot: "papers" is about the car you sit in, "insured" is the policy and the cars in your name.
local function policy(on, models, every)
  local cars = {} for _, m in ipairs(models or {}) do cars[string.format("%X", vh.joaat(m))] = true end
  T.emit("economy", {papers = {licence = true, registered = false, insured = false}, insured = {health = false, car = on, cars = cars, every = every}}) T.wait(60)
end
local function places(list) T.emit("place_found", {["for"] = "market", list = list}) T.wait(60) end
local DEALER, WORKSHOP = {name = "Karin Dealership", what = "dealer", x = 700.0, y = 0.0, ground = 5.0}, {name = "Lowballers Customs", what = "repair", x = 1500.0, y = 0.0, ground = 5.0}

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
  places({DEALER, {name = "Yacht Showroom", what = "dealer", x = 5.0, y = 5.0}}) T.wait(1100)
  T.ok("ready in three minutes, at a real dealer's", Y.lives(Y.cars[1]) == "coming" and Y.where(Y.cars[1]) == "ready in 3 min, Karin Dealership", Y.where(Y.cars[1]))
  local _, letter = T.sent("mail")
  T.ok("a letter about it", letter and letter.app == "market.forecourt", letter and letter.app)
  do local k, b = T.sent("car_bought") T.ok("and the offices and the police hear of it", k == 1 and b.model == "sultan" and b.sum == r.price and b.t ~= nil, tostring(k)) end
  played(200) F.tick()
  T.ok("then it is told", T.told("Sultan is ready: Karin Dealership, Test Beach") and Y.lives(Y.cars[1]) == "pickup", T.notices())
  T.mark() use("forecourt", "m:" .. Y.cars[1].id, "Show me the way") T.wait(60) do local k, g = T.sent("guide_to") T.ok("the way there", k == 1 and g.x == 700, tostring(k)) end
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
T.case("a car stands where you left it", function()
  begin(1000, 0)
  local told, there = {}, false                  -- its own picture: the menu is told which car it is
  T.fakeVh("has", function() return true end)
  T.fakeVh("car_mine", function(v, mark) told[#told + 1] = {e = v, mark = mark} return true end)
  T.fakeVh("car_picture", function(mark) return there and "own:" .. mark or nil end)
  local a, b = own("sultan", {at = at(100.0)}), own("bison", {state = 60, faults = {"engine"}, at = at(100.0, 20.0)})
  local o = here(a)
  local e = w.cars[o.e]
  T.ok("made at its place, to the metre", S.far(e, a.at) < 0.5 and math.abs(e.h - a.at.h) < 0.01, string.format("%.2f m", S.far(e, a.at)))
  T.ok("its parts are written down", a.parts and #a.parts == 3, a.parts and #a.parts)
  local mine = table.concat(a.parts, ",")
  local p = here(b)
  T.ok("the second one beside it", p ~= nil and Y.stands(a) and w.made == 2, w.made .. " made")
  T.near("worn: the body at 60 %", w.cars[p.e].body, 0.6, 0.01)
  T.near("a tired engine is felt", w.cars[p.e].engine, 0.42, 0.01)
  T.ok("no mark on the map", T.need("marks", "=yard")[a.id] == nil, "")
  H.cfg.show = true T.wait(1100) T.ok("the switch puts one there", T.need("marks", "=yard")[a.id] ~= nil and T.need("marks", "=yard")[b.id] ~= nil, "") H.cfg.show = false T.wait(1100) T.ok("and takes it away", next(T.need("marks", "=yard")) == nil, "")
  T.ok("nobody has sat in it: nothing said, the picture of the model", #told == 0 and page("forecourt", "m:" .. a.id)[1].picture == "sultan" and item("forecourt", "mine", a.name).picture == nil, #told .. " times")
  w.sits = o.e e.x = e.x + 100 T.wait(1100)
  T.ok("you sit in it: said once, with a word of its own", #told == 1 and told[1].e == o.e and type(a.mark) == "string" and a.mark == told[1].mark and #a.mark <= 60, tostring(a.mark))
  there = true
  T.ok("its own picture, on its page and in the list", page("forecourt", "m:" .. a.id)[1].picture == "own:" .. tostring(a.mark) and item("forecourt", "mine", a.name).picture == "own:" .. tostring(a.mark), "")
  T.near("the miles count at the wheel", a.miles, 100 / 1609.344, 0.03)
  T.ok("the papers know that you sit in it", Y.lives(a) == "you" and H.lost.towWhy(a) == "Get out of it first", Y.lives(a))
  e.body = 0.7 T.wait(1100)
  T.near("a dent lowers the condition", a.state, 70, 1)
  go(e.x, e.y) w.sits = nil T.wait(1100)
  T.ok("you get out: here it stays", a.at.x == e.x and Y.lives(a) == "parked" and Y.where(a) == "last parked in Test Beach", Y.where(a))
  local left = {x = a.at.x, y = a.at.y}
  go(5000.0) T.wait(1200)
  T.ok("far away both are given back, and keep their places", #T.need("live", "=yard") == 0 and e.gone and a.at.x == left.x and #Y.cars == 2, "")
  go(left.x - 100) o = here(a)
  T.ok("you come back: in its place, with its dent", o and S.far(w.cars[o.e], left) < 0.5 and math.abs(w.cars[o.e].body - 0.7) < 0.01, o and string.format("%.2f m", S.far(w.cars[o.e], left)))
  local parts = {} for id in pairs(w.cars[o.e].parts) do parts[#parts + 1] = id end table.sort(parts)
  T.ok("the same parts as before, and no others", table.concat(parts, ",") == mine, table.concat(parts, ",") .. " / " .. mine)
  w.cars[o.e].x = left.x + 4 T.wait(1100) T.near("somebody pushed it: there it stays", a.at.x, left.x + 4, 0.1)
  w.cars[o.e].gone = true T.emit("player_spawned", {}) T.wait(1200)
  o = here(a) T.ok("a load took it: made again", o and not w.cars[o.e].gone and math.abs(w.cars[o.e].x - left.x - 4) < 0.5 and #Y.cars == 2, #Y.cars .. " cars")
  w.cars[o.e].dead = true T.wait(2200)
  T.ok("a wreck stays yours", a.wreck == true and Y.where(a) == "a wreck" and T.told("is a wreck") and not Y.stands(a), T.notices())
  places({WORKSHOP}) T.purse(0, 100000) use("forecourt", "m:" .. a.id, "Have it put right") settled() T.wait(1100)
  T.ok("the workshop has it, and says when", a.wreck == nil and a.state == 100 and a.at == nil and Y.where(a) == "ready in 2 min, Lowballers Customs" and select(2, T.purse()) < 100000, Y.where(a))
  played(130) go(1450.0) o = here(a)
  T.ok("there it stands, to be fetched", o ~= nil and S.far(w.cars[o.e], WORKSHOP) < 60 and Y.lives(a) == "pickup", Y.where(a))
  w.sits = o.e T.wait(1100) T.ok("you sit down: fetched", a.pick == nil and Y.lives(a) == "you", "")
  w.sits = nil w.refuse = true own("bison", {at = at(1500.0, 60.0)}) T.mark() T.wait(3300)
  T.ok("spawning is off: it says so, once", select(2, T.notices():gsub("experimental spawning", "")) == 1, T.notices())
  H.cfg.paint, w.sits = true, 900900 w.cars[900900] = {key = 5, x = 0, y = 0, z = 5, h = 0, body = 1, engine = 1, parts = {}}
  w.paint = {[vh.joaat("paint1_colour")] = 777}
  local list = Y.paintOf(900900)
  T.ok("the paint of the car you sit in", #list == 1 and list[1] == 777, #list)
end)

T.case("the nearest three, unseen, and nothing in a mission", function()
  begin(1000, 0)
  local c = {} for i = 1, 5 do c[i] = own("sultan", {at = at(40.0 + i * 15)}) end
  T.till(6000, function() return #T.need("live", "=yard") == 3 end) T.wait(2300)
  T.ok("three of five, the nearest", #T.need("live", "=yard") == 3 and Y.stands(c[1]) and Y.stands(c[2]) and Y.stands(c[3]), #T.need("live", "=yard"))
  go(170.0) T.till(6000, function() return Y.stands(c[4]) and Y.stands(c[5]) end)
  T.ok("you walk on: the others come, the far ones go", Y.stands(c[4]) and Y.stands(c[5]) and #T.need("live", "=yard") == 3, #T.need("live", "=yard"))
  begin(1000, 0) T.fakeVh("world_to_screen", function() return 0.5, 0.5 end)
  local a = own("sultan", {at = at(50.0)}) T.wait(3300)
  T.ok("not before your eyes", not Y.stands(a) and w.made == 0, w.made .. " made")
  go(-60.0) T.ok("110 m off nobody sees it", here(a) ~= nil, "")
  begin(1000, 0) w.mission = true a = own("sultan", {at = at(50.0)}) T.wait(2300)
  T.ok("nothing is made in a mission", w.made == 0, w.made .. " made") w.mission = nil here(a)
  w.mission = true go(5000.0) T.wait(1300) T.ok("nor taken away", Y.stands(a) and w.released == 0, w.released .. " released")
  w.cars[Y.of(a).e].dead = true T.mark() T.wait(1300) T.ok("a wreck in a mission: written down, said later", a.wreck and T.notices() == "" and w.released == 0, T.notices())
  w.mission = nil T.wait(1300) T.ok("then it is told", T.told("is a wreck") and not Y.stands(a), T.notices())
  T.mark() T.emit("my_cars_ask", {}) T.wait(60) local _, v = T.sent("my_cars")
  T.ok("the others hear where each one is", v and #v.list == 1 and v.list[1].id == a.id and v.list[1].state == "wreck", v and v.list[1] and v.list[1].state)
end)

T.case("is there room for it", function()      -- a full car park, 24 December 2026: a car stood on top of a parked one
  begin(1000, 0)
  local function park(x, y) w.parked = (w.parked or 900700) + 1 w.cars[w.parked] = {x = x, y = y, z = 5.0, body = 1, engine = 1, parts = {}} return w.parked end
  local function gap(e) local least = 1e9 for k, c in pairs(w.cars) do if k ~= e and not c.gone then least = math.min(least, math.sqrt((c.x - w.cars[e].x) ^ 2 + (c.y - w.cars[e].y) ^ 2)) end end return least end
  local function patience() for _, x in pairs(T.need("waits", "=yard")) do x.n = 19 end end
  go(830.0) local l, r = park(897.4, 0), park(902.6, 0)
  local a = own("sultan", {at = at(900.0)}) here(a)
  T.ok("its own bay between two others: right there", Y.of(a) and w.cars[Y.of(a).e].x == 900 and w.cars[Y.of(a).e].y == 0, "")
  w.cars[l].gone, w.cars[r].gone = true, true Y.putAway(Y.of(a), "test") local other = park(900, 0.5) T.mark() T.wait(2300)
  T.ok("somebody stands in it: it waits a while", not Y.stands(a) and T.notices() == "", T.notices())
  patience() here(a)
  T.ok("then as near as there is room, and it says so", Y.of(a) and gap(Y.of(a).e) >= 6 and math.abs(a.at.x - 900) + math.abs(a.at.y) <= 60 and T.told("Somebody took the place"), string.format("%.1f m", Y.of(a) and gap(Y.of(a).e) or -1))
  Y.putAway(Y.of(a), "test") a.at = at(900.0) for x = 840, 960, 6 do for y = -30, 30, 6 do park(x, y) end end local made = w.made T.mark() T.wait(1100) patience() T.wait(3300)
  T.ok("no room there either: it says so once", not Y.stands(a) and w.made == made and select(2, T.notices():gsub("as soon as there is room", "")) == 1, T.notices())
  for e, c in pairs(w.cars) do c.gone = true end T.ok("room: there it is", here(a) ~= nil and a.at.x == 900 and w.made == made + 1, "")
  T.ok("a viewing finds no room", (function() for x = 730, 930, 6 do for y = -96, 96, 6 do park(x, y) end end T.wait(60) return tostring(Y.view(a, "Otis", {})):find("Every place near you is taken", 1, true) ~= nil end)(), "")
end)

T.case("waiting to be fetched", function()
  begin(0, 50000)
  local a = own("sultan") places({DEALER, WORKSHOP}) T.wait(1100)
  T.ok("one without a place waits at a dealer's", Y.lives(a) == "pickup" and a.pick.name == "Karin Dealership" and w.made == 0, Y.where(a))
  T.mark() T.emit("places_ask", {}) T.wait(60) local _, p = T.sent("places")
  T.ok("Map markers leads there", p and p.from == "My cars" and #p.list == 1 and p.list[1].x == 700, p and #p.list)
  go(650.0) local o = here(a) local c = w.cars[o.e]
  T.near("beside the lane, not on it", c.y, 4.5, 0.6)
  T.ok("and still waiting", Y.lives(a) == "pickup" and a.at ~= nil, Y.lives(a))
  go(5000.0) T.wait(1200) go(650.0) o = here(a) T.ok("it waits as long as you like, in the same place", w.cars[o.e].x == c.x and w.cars[o.e].y == c.y and Y.lives(a) == "pickup", "")
  w.sits = o.e T.wait(1100) w.cars[o.e].x = 900.0 T.wait(100) go(900.0, c.y) w.sits = nil T.wait(1100)
  T.ok("driven off and parked: it stays there", Y.lives(a) == "parked" and a.at.x == 900 and a.pick == nil, Y.lives(a))
  T.mark() T.emit("places_ask", {}) T.wait(60) _, p = T.sent("places") T.ok("now the map does not tell", #p.list == 0, #p.list)
  local l = {no = 7, model = "bison", name = "Bison", state = 80, miles = 10, value = 9000, start = 1000, step = 100, reserve = 0, high = 3000, max = 3000, who = -1, bids = 1, ends = H.live(), bidders = {}}
  places({{name = "Ocean Beach Parking", what = "parking", x = 1200.0, y = 0.0, ground = 5.0}}) clear(G.state.list) G.state.list[1] = l T.need("hammer", "=gavel")(l) T.till(6000, function() return #Y.cars == 2 end) T.wait(1100)
  local b = Y.cars[2] T.ok("a car from the auction: at its pick-up place", b and Y.lives(b) == "pickup" and b.pick.name == "Ocean Beach Parking", b and Y.where(b))
  T.set("known", {}, "=lost") T.set("answered", nil, "=lost") T.set("askedAt", -1e9, "=lost") clear(Y.cars) a = own("sultan") T.mark() T.wait(1100)
  T.ok("no place known: asked for", T.sent("place_find") == 4 and Y.lives(a) == "none", T.sent("place_find") .. " times")
  T.set("askedAt", vh.ticks() - 9000, "=lost") T.till(4000, function() return a.at ~= nil end)
  T.ok("nobody answers: beside a road, some hundred metres off", a.at and S.far(a.at, w.at) > 100 and S.far(a.at, w.at) < 720 and Y.lives(a) == "pickup", Y.where(a))
end)

T.case("stolen, from the empty place to the end", function()
  begin(1000, 100000)
  local a = own("sultan", {at = at(900.0), eyes = 0})
  local night, day = H.lost.risk(a, 23), H.lost.risk(a, 12)
  T.ok("seldom: under one in twenty, less by day", night > 0 and night < 0.05 and day < night / 3, string.format("%.4f and %.4f", night, day))
  a.eyes = 12 T.ok("less where people are", H.lost.risk(a, 23) < night / 3, "") a.eyes = 0
  T.emit("places", {from = "Homes", list = {{name = "Flat", x = 930.0, y = 0.0, z = 5.0}, {name = "For sale: Villa", x = 0.0, y = 0.0, z = 0.0}}}) T.wait(60)
  T.ok("never at a home of yours", H.lost.risk(a, 23) == 0 and H.lost.atHome(a.at) and not H.lost.atHome({x = 0, y = 0}), "")
  T.emit("places", {from = "Homes", list = {}}) T.emit("places", {from = "Gangs", list = {{name = "g", x = 950.0, y = 0.0, z = 0.0}}}) T.wait(60)
  T.near("more where a gang is", H.lost.risk(a, 23), night * 2, 1e-6)
  local was = H.lost.dice T.later(function() H.lost.dice = was end) H.lost.dice = function() return 0 end
  T.need("_ENV").vh.store.set("stolen_at", -1e9)
  H.cfg.theft = false T.set("rollAt", 0, "=lost") T.wait(1200) T.ok("the switch is off: nothing", a.stolen == nil, "")
  H.cfg.theft = true T.set("rollAt", 0, "=lost") T.mark() T.wait(1200)
  T.ok("gone, and nobody tells you", a.stolen ~= nil and T.notices() == "" and Y.where(a) == "last parked in Test Beach", T.notices())
  go(850.0) T.wait(1300) T.ok("no car there", w.made == 0, "")
  go(890.0) T.wait(1200) T.ok("you find the empty place", a.stolen.seen and T.told("is gone") and T.sent("mail") == 1 and Y.where(a) == "stolen", T.notices())
  T.ok("nobody buys what is not there", F.dealer(a) > 0 and Y.take(a) == "It was stolen. Report it first" and item("forecourt", "m:" .. a.id, "To a dealer") == nil, "")
  use("forecourt", "m:" .. a.id, "Report it stolen") T.ok("reported, once", a.stolen.told == S.day() and item("forecourt", "m:" .. a.id, "Report it stolen").why == "The police look for it already", "")
  local told, theft = T.sent("car_theft") T.ok("the police hear of it, once", told == 1 and theft.id == a.stolen.id and theft.name == a.name and theft.area == "Test Beach" and a.stolen.over == S.day() + 3, tostring(theft and theft.id))
  a.stolen.found, a.stolen.over = true, S.day() + 1 places({{name = "Vice Beach Police Department", what = "police", x = 2000.0, y = 0.0, ground = 5.0}})
  H.lost.day(S.day()) T.ok("not today", a.stolen ~= nil, "") w.day = 11 H.lost.day(S.day()) T.wait(1200)
  T.ok("found: at a police station, with some dents", a.stolen == nil and a.state < 95 and a.state >= 20 and Y.where(a) == "waits for you, Vice Beach Police Department, Test Beach", Y.where(a))
  go(1950.0) T.ok("there it stands", here(a) ~= nil, "")
  local b = parked("sultan", {at = at(3000.0), loan = {each = 500, n = 4, from = 1}, paid = 50000}) go(8000.0) T.wait(1200)
  H.lost.steal(b) H.lost.missing(b) H.lost.report(b) b.stolen.found, b.stolen.over = false, S.day() local left, pays = F.restOf(b), H.lost.pays(b) local had = walletAndBank()
  T.ok("nine tenths of its worth, less what is open", left == 2000 and pays == C.rounded(C.worth(b) * 0.9) - 2000, "$" .. pays)
  H.lost.day(S.day()) T.till(20000, function() return B.owed() == 0 and not B.busy() end)
  T.ok("not found: the insurance pays, once", Y.byId(b.id) == nil and walletAndBank() == had + pays, "$" .. walletAndBank() - had)
  local d = own("sultan", {at = at(9300.0)}) policy(true, {"sultan"}) T.ok("on foot the policy counts, for the cars in your name", H.lost.insured(d) and not H.lost.insured({model = "bison"}), "")
  policy(false, {"sultan"}) T.ok("no policy: not covered", not H.lost.insured(d), "") policy(true, {}, true) T.ok("papers are not needed: every car is", H.lost.insured(d), "")
  T.emit("economy", {papers = {insured = false}}) T.wait(60) T.ok("an older Economy: as it says", not H.lost.insured(d), "") Y.remove(d, "sold")
  policy(false) local c = own("bison", {at = at(9500.0)}) H.lost.steal(c) H.lost.missing(c) H.lost.report(c)
  T.ok("without an insurance the police find it, later", c.stolen.found == true and c.stolen.over == S.day() + 4, c.stolen.over - S.day())
end)

T.case("stolen, and Police Supremacy answers", function()
  begin(1000, 100000) places({{name = "Vice Beach Police Department", what = "police", x = 2000.0, y = 0.0, ground = 5.0}})
  local function gone(more) local c = own("sultan", {at = at(900.0)}) H.lost.steal(c) H.lost.missing(c) H.lost.report(c) for k, v in pairs(more or {}) do c.stolen[k] = v end return c end
  local function says(c, found) T.mark() T.emit("car_theft_over", {from = "police-supremacy", id = c.stolen.id, found = found}) T.wait(1200) end
  local a = gone({found = false}) T.emit("car_theft_over", {id = "somebody:1", found = true}) T.wait(1200) T.ok("not an answer to this one", a.stolen ~= nil, "")
  says(a, true) T.till(4000, function() return Y.lives(a) == "pickup" end) T.ok("found, whatever was thought here, and no second letter", a.stolen == nil and Y.where(a):find("Vice Beach Police Department", 1, true) and T.sent("mail") == 0 and T.told("The police have found"), Y.where(a))
  says({stolen = {id = "market:" .. a.id .. ":10"}}, false) T.ok("said again: nothing more", Y.byId(a.id) == a and a.stolen == nil, "")
  local b = gone({found = true}) local had, pays = walletAndBank(), H.lost.pays(b) says(b, false) T.till(20000, function() return not B.busy() and walletAndBank() ~= had end)
  T.ok("not found: the insurance pays", Y.byId(b.id) == nil and walletAndBank() == had + pays, "$" .. walletAndBank() - had)
  policy(false) local c = gone() says(c, false)
  T.ok("not found and not insured: it turns up, two days later", c.stolen.found and c.stolen.over == S.day() + 2 and T.told("turns up after all"), T.notices())
  w.day = w.day + 2 T.wait(1200) T.ok("the police of the day speak first", c.stolen ~= nil, "") played(20) T.wait(1200) T.till(4000, function() return Y.lives(c) == "pickup" end) T.ok("then it is there", c.stolen == nil and Y.where(c):find("Police Department", 1, true) ~= nil, Y.where(c))
end)

T.case("a wreck: the insurance, a tow truck and a cab", function()
  local parts = {["city-services"] = true, rides = true} local panel
  local function crash(more) begin(20000, 500000) T.fakeVh("better", {running = function(id) return parts[id] == true end}) panel = nil T.fakeVh("decide", function(o) panel = o return 7 end) T.fakeVh("free", nil)
    T.emit("places", {from = "Homes", list = {{name = "Flat", x = 5000.0, y = 0.0, z = 5.0}, {name = "For sale: Villa", x = 200.0, y = 0.0, z = 5.0}}}) T.wait(60)
    if not (more and more.bare) then policy(true, {"sultan"}) end
    local c = parked("sultan", {state = 90, loan = more and more.loan}) go(28.0) T.mark() w.cars[Y.of(c).e].dead = true T.wait(1300) return c end
  local S_free = S.free T.later(function() S.free = S_free end) S.free = function() return true end
  local a = crash() local _, m = T.sent("mail") local worth = C.worth({model = "sultan", state = 90, paid = a.paid})
  T.ok("insured: a letter with the choice", m and m.id == a.claim.id and #m.replies == 2 and m.sender == "Car insurance", m and m.subject)
  T.ok("paid by what it was worth before", H.lost.pays(a) == C.rounded(worth * .9) and a.state == 5, "$" .. H.lost.pays(a))
  T.ok("the wreck waits for the truck", Y.stands(a) and w.released == 0) T.till(8000, function() return panel end)
  T.ok("three things to send", panel and #panel.options == 3 and panel.options[2].right == "Flat", panel and #panel.options) panel.on_answer("both") T.wait(60)
  local _, r = T.sent("ride_ask") local _, s = T.sent("service_ask") T.ok("a cab home and a tow truck", r and r.x == 5000.0 and s and s.kind == "tow" and s.from == "market", s and s.kind)
  T.emit("service_state", {id = s.id, state = "working"}) T.wait(60) T.set("after", (function() local x = T.get("after", "=lost") x.work = vh.ticks() - 9000 return x end)(), "=lost") T.wait(2300)
  T.ok("it has it, and leaves", not Y.stands(a) and T.sent("service_done") == 1 and T.told("The insurance has written to you"), T.notices())
  local own = H.lost.excess(a) local had = walletAndBank() T.ok("a share, not all of it", own < C.repair(a) and own >= 250, "$" .. own) T.mark() T.emit("mail_reply", {from = "market", id = m.id, reply = "repair"}) settled()
  local _, cl = T.sent("car_claim") T.ok("put right for the share", had - walletAndBank() == own and a.state == 100 and a.wreck == nil and a.claim == nil and Y.lives(a) ~= "wreck", "$" .. had - walletAndBank())
  T.ok("the insurer counts the rest", cl and cl.fault == "own" and cl.sum > 1000, cl and cl.sum) local _, st = T.sent("car_owned") T.ok("Car care hears that it is new", st and st.why == "fixed" and st.state == 100 and st.fuel == .5, st and st.why)
  a = crash{loan = {each = 500, n = 4, from = 1}} local sum = H.lost.pays(a) T.ok("less what is open at the bank", sum == C.rounded(worth * .9) - 2000 and item("forecourt", "m:" .. a.id, "Pay it out") ~= nil, "$" .. sum) had = walletAndBank()
  use("forecourt", "m:" .. a.id, "Pay it out") T.till(20000, function() return B.owed() == 0 and not B.busy() and Y.byId(a.id) == nil end) T.ok("paid out, once, and it is gone", walletAndBank() == had + sum and Y.byId(a.id) == nil, "$" .. walletAndBank() - had)
  T.mark() T.emit("mail_reply", {from = "market", id = "wreck:" .. a.id .. ":10", reply = "payout"}) T.wait(300) T.ok("the letter answered later: nothing more", walletAndBank() == had + sum and T.sent("car_claim") == 0)
  a = crash() T.purse(10, 10) T.emit("mail_reply", {from = "market", id = a.claim.id, reply = "repair"}) T.wait(200) T.ok("no money: the choice stays open", a.claim ~= nil and a.wreck and T.told("keeps the choice open"), T.notices())
  a = crash() T.till(8000, function() return panel end) w.mission = true T.wait(1300) T.ok("a mission: nothing hangs", T.get("after", "=lost") == nil) w.mission = nil T.ok("and the wreck goes as before", T.till(3000, function() return not Y.stands(a) end))
  a = crash() T.till(8000, function() return panel end) panel.on_answer("tow") T.wait(60) _, s = T.sent("service_ask") T.emit("service_state", {id = s.id, state = "none"}) T.ok("no truck is free: it goes as before", T.till(3000, function() return not Y.stands(a) end) and a.wreck)
  a = crash() T.till(8000, function() return panel end) panel.on_answer("tow") T.wait(60) _, s = T.sent("service_ask") T.ok("the car is lent to the tow service", s.car ~= nil and s.lent == true and s.to == "asker")
  T.emit("service_state", {id = s.id, state = "working", hook = true}) T.wait(60) T.ok("they hook it up: it is not taken away under their hands", T.get("after", "=lost").work == nil and Y.stands(a)) T.emit("service_state", {id = s.id, state = "delivered", hook = true}) T.ok("it went with them", T.till(3000, function() return not Y.stands(a) end) and T.get("after", "=lost") == nil and a.wreck)
  a = crash() panel = nil
  if T.in_phone then T.in_phone(true) T.till(8000, T.panel) local p = T.panel() T.ok("with the phone in the hand it asks there", p ~= nil and p.kind == "phone_call" and #p.options == 3 and panel == nil, p and p.kind) T.in_phone(false) if p then T.answer(nil) end
  else T.till(8000, function() return panel end) panel.on_answer(nil) end
  T.till(1300, function() return not Y.stands(a) end) T.ok("I manage: nothing is sent", T.sent("ride_ask") == 0 and T.sent("service_ask") == 0 and not Y.stands(a))
  parts = {} a = crash{bare = true} policy(false) T.wait(1300) T.ok("nobody to send: no question", panel == nil and not Y.stands(a))
  begin(1000, 1000) policy(false) a = parked("sultan") T.mark() w.cars[Y.of(a).e].dead = true T.wait(2500) T.ok("not insured: as before, the app has it put right", a.claim == nil and T.sent("mail") == 0 and T.told("The app can have it put right") and item("forecourt", "m:" .. a.id, "Pay it out") == nil, T.notices())
  begin(1000, 1000) policy(true, {"sultan"}) H.cfg.wreck = false a = parked("sultan") w.cars[Y.of(a).e].dead = true T.wait(2500) T.ok("switched off: as before", a.claim == nil and T.told("The app can have it put right"))
end)

T.case("what a car is like, for Car care", function()
  begin(20000, 900000) T.mark() local a = own("sultan") local _, v = T.sent("car_owned") T.ok("a new one: whole and nearly full", v and v.key == tostring(vh.joaat("sultan")) and v.state == 100 and v.fuel == .9 and v.why == "bought" and #v.faults == 0, v and v.fuel)
  T.mark() own("bison", {state = 60, miles = 50000, faults = {"tyres", "frame"}, hidden = {frame = true}}) _, v = T.sent("car_owned") T.ok("a used one: what you know of is told", v.state == 60 and #v.faults == 1 and v.faults[1] == "tyres" and v.fuel >= .2 and v.fuel <= .7, v.fuel)
  T.mark() H.lost.steal(a) H.lost.missing(a) H.lost.report(a) a.stolen.found, a.stolen.over = true, S.day() H.lost.day(S.day()) T.wait(60) _, v = T.sent("car_owned") T.ok("found by the police: an empty tank", v and v.why == "found" and v.fuel == .05, v and v.fuel)
end)

T.case("towed, or lost in a race", function()
  begin(20000, 500000) local key = tostring(vh.joaat("sultan")) local a = parked("sultan") local e = Y.of(a).e w.cars[e].x = 60.0
  T.emit("car_towed", {from = "city-traffic", key = key, at = {x = 60.0, y = 0.0, z = 5.0}, name = "Ocean Garage", fee = 180}) T.wait(60) T.ok("it stands at the car park", a.towed and a.at.x == 60.0 and Y.where(a):find("towed to the car park Ocean Garage", 1, true) ~= nil, Y.where(a))
  go(900.0) T.wait(1300) T.ok("you walk off: it is put away", not Y.stands(a)) go(30.0) here(a) T.ok("made again: still locked, and the fee stands", a.towed ~= nil and count("VEHICLE::SET_VEHICLE_DOORS_LOCKED") >= 1, count("VEHICLE::SET_VEHICLE_DOORS_LOCKED"))
  T.purse(10, 0) T.ok("no money", press("Get your car back") and a.towed ~= nil and T.told("Not paid"), T.notices()) T.purse(1000, 0) press("Get your car back") T.ok("paid once: yours again", a.towed == nil and T.purse() == 820 and not press("Get your car back"), T.purse())
  T.emit("car_towed", {key = key, at = {x = a.at.x, y = 0.0}, fee = 180}) T.wait(60) T.emit("car_towed", {key = key, at = {x = a.at.x, y = 0.0}, paid = true}) T.wait(60) T.ok("paid at City traffic: free", a.towed == nil)
  T.emit("car_towed", {key = key, at = {x = 5000.0, y = 0.0}, fee = 180}) T.emit("car_towed", 7) T.wait(60) T.ok("another car of that kind is not yours", a.towed == nil)
  T.mark() T.emit("car_lost", {from = "street-race", key = key, at = {x = 5000.0, y = 0.0}, to = "Rico"}) T.wait(60) T.ok("not somebody else's", Y.byId(a.id) == a)
  a.loan = {each = 500, n = 4, from = 1} policy(false) T.emit("car_lost", {from = "street-race", key = key, at = a.at, to = "Rico"}) T.wait(60) local _, b = T.sent("bill")
  T.ok("lost: off your list", Y.byId(a.id) == nil and not Y.stands(a) and T.told("belongs to Rico now"), T.notices()) T.ok("the loan stays yours", b and b.amount == 2000, b and b.amount)
end)

T.case("the app Locator: who has a tracker", function()
  begin(20000, 500000) places({WORKSHOP}) local R = H.tracker
  local BASIC, LOUD = vh.joaat("basic_tracker"), vh.joaat("advanced_tracker_alarm")
  T.ok("the game's own numbers", BASIC == 0x8BC8BE8D and vh.joaat("military_tracker") == 0x6CFDDD3E, string.format("%X", BASIC))
  local a, b, d = own("sultan", {at = at(900.0), parts = {1, 2, BASIC}}), own("bison", {at = at(1200.0), parts = {1, 2}}), own("sultan", {at = at(9000.0)})
  T.ok("one from the factory, one without, one nobody has looked at", select(2, R.of(a)) == "factory" and R.of(a) == "plain" and R.of(b) == nil and select(2, R.of(b)) == "none" and select(2, R.of(d)) == "unknown", "")
  T.ok("the front page", page("locator")[1].right == "1" and R.line() == "1 of 3 cars have a tracker" and item("locator", "", a.name).right ~= nil, R.line())
  T.ok("where it is", item("locator", "t:" .. a.id, "Test St") ~= nil and item("locator", "t:" .. b.id, "Lead me there") == nil, "")
  use("locator", "t:" .. a.id, "Lead me there") local sent, way = T.sent("guide_to") T.ok("the way there", sent == 1 and way.x == 900.0, tostring(sent))
  use("locator", "t:" .. a.id, "Show it on the map") T.wait(1100) T.ok("one mark, for this one only", T.need("marks", "=yard")[a.id] ~= nil and T.need("marks", "=yard")[b.id] == nil, "")
  local _, told = T.sent("my_cars") T.ok("others hear that it has one", told and told.list[1].marked == true and told.list[2].marked == nil, "")
  use("locator", "t:" .. a.id, "Take it off the map") T.wait(1100) T.ok("and off again", T.need("marks", "=yard")[a.id] == nil, "")
  T.ok("not from afar", R.why(b, "plain") == "Sit in it" and R.why(a, "plain") == "It has one already" and R.why(d, "plain") == "Nobody has looked yet whether it has one", R.why(b, "plain"))
  go(1190.0) here(b) w.sits = Y.of(b).e T.wait(1100) T.ok("at a workshop only", R.why(b, "plain") == "Drive it to a workshop first", tostring(R.why(b, "plain")))
  w.cars[w.sits].x = 1490.0 T.wait(1100) local price, had = R.price(b, "alarm"), walletAndBank()
  T.ok("dear, and the one with an alarm more so", R.price(b, "plain") >= 4000 and price > R.price(b, "plain") * 1.5, "$" .. R.price(b, "plain") .. ", $" .. price)
  use("locator", "t:" .. b.id, "Tracker with alarm") settled() T.ok("fitted and paid once", R.of(b) == "alarm" and walletAndBank() == had - price, "$" .. had - walletAndBank())
  T.ok("nothing left to buy", item("locator", "t:" .. b.id, "Tracker with alarm") ~= nil and item("locator", "t:" .. b.id, "At a workshop") == nil, "")
  w.sits = nil
end)

T.case("stolen, with a tracker", function()
  begin(20000, 500000) places({{name = "Vice Beach Police Department", what = "police", x = 2000.0, y = 0.0, ground = 5.0}}) local R = H.tracker
  local function gone(sends, kind) local c = own("sultan", {at = at(900.0), parts = {1}, fitted = kind or "plain"}) H.lost.steal(c) c.stolen.sends = sends T.set("triedAt", -1e9, "=tracker") return c end
  local n, sent = 0, 0 for i = 1, 400 do local c = {id = i, model = "sultan", fitted = "plain", stolen = {}} R.taken(c, H.dice(i * 409)) n = n + 1 if c.stolen.sends then sent = sent + 1 end end
  T.ok("the thieves find three in ten", sent / n > 0.6 and sent / n < 0.8, sent .. " of " .. n)
  T.mark() local a = gone(true) T.wait(1200) T.ok("without an alarm nobody tells you", a.stolen.trace ~= nil and T.notices() == "", T.notices())
  T.ok("the app does", item("locator", "t:" .. a.id, "The signal comes from") ~= nil and a.stolen.seen, "")
  T.mark() use("locator", "t:" .. a.id, "Fetch it yourself") local _, way = T.sent("guide_to")
  T.ok("it waits where the signal is", a.stolen == nil and Y.lives(a) == "pickup" and way and math.abs(way.x - a.at.x) < 1 and a.state < 98, Y.where(a))
  local b = gone(true) T.wait(1200) page("locator", "t:" .. b.id) T.mark() use("locator", "t:" .. b.id, "Send the police there") local _, theft = T.sent("car_theft")
  T.ok("the police follow the signal", theft and theft.signal == true and b.stolen.found and b.stolen.over == S.day() + 1 and item("locator", "t:" .. b.id, "Fetch it yourself").why ~= nil, "")
  local c = gone(false, "alarm") T.mark() T.wait(1200) T.ok("an alarm tells you at once, also when the signal ends", T.told("somebody is driving off") and c.stolen.seen and not R.sends(c), T.notices())
  T.ok("and the app has nothing", item("locator", "t:" .. c.id, "the signal is gone") ~= nil and item("locator", "t:" .. c.id, "Fetch it yourself") == nil, "")
  local d = own("bison", {at = at(900.0), parts = {1}}) H.lost.steal(d) T.wait(1200) T.ok("without a tracker all is as before", d.stolen.sends == nil and d.stolen.trace == nil and not d.stolen.seen, "")
end)

T.case("a car of the Backroom is one of yours", function()
  begin(1000, 100000) local V = T.need("_ENV").vh local e = V.spawn_vehicle(V.find_model("sultan"), {x = 10.0, y = 0.0, z = 5.0}, 0.0) w.sits = e go(10.0)
  local n0, sale = #Y.cars, {from = "backroom", model = "sultan", name = "A fast car", sum = 4800, trade = true, stolen = true, at = at(10.0)}
  T.mark() T.emit("car_bought", sale) T.wait(200) local c = Y.cars[#Y.cars]
  T.ok("the one you sit in, and no second one", #Y.cars == n0 + 1 and c.paid == 4800 and c.hot and Y.of(c) and Y.of(c).e == e and Y.where(c) ~= nil and T.told("is yours"), T.notices())
  T.emit("car_bought", sale) T.wait(200) T.ok("told twice: one car", #Y.cars == n0 + 1, #Y.cars - n0)
  T.emit("car_bought", {from = "car-trade", model = "sultan", sum = 1, trade = true}) T.wait(200) T.ok("without a place it stays with whoever sold it", #Y.cars == n0 + 1, "")
  T.ok("no dealer and no auction takes it, and it says what does", (item("forecourt", "m:" .. c.id, "To a dealer").why or ""):find("no papers") and H.lost.risk(c, 23) == 0, tostring(item("forecourt", "m:" .. c.id, "To a dealer").why))
  w.sits = nil T.wait(1200) go(2000.0) T.wait(1200) T.ok("left there, it stays there", c.at and not Y.of(c) and Y.lives(c) == "parked", Y.where(c)) go(20.0) local o = here(c) T.ok("and is made again", o ~= nil, "")
  if o then w.sits = o.e T.set("live", H.live() + 9000) T.ok("as parts", G.scrap() == nil and Y.byId(c.id) == nil, tostring(G.scrapWhy())) w.sits = nil end
end)

-- The Backroom holds the car until its event is over: Market asks at once, hears "taken", and asks again when it is let go.
T.case("a car of the Backroom is held from the moment they let it go", function()
  begin(1000, 100000) local V = T.need("_ENV").vh local e = V.spawn_vehicle(V.find_model("sultan"), {x = 10.0, y = 0.0, z = 5.0}, 0.0) w.sits = e go(10.0)
  local theirs, asked, held = true, 0, false
  T.fakeVh("adopt", function(x) if x == e then asked = asked + 1 if theirs then return false, "taken" end held = true end return true end)
  T.emit("car_bought", {from = "backroom", model = "sultan", name = "A fast car", sum = 4800, trade = true, stolen = true, at = at(10.0)}) T.wait(100) theirs = false
  T.till(2000, function() return held end) T.ok("held, asked twice", held and asked == 2, asked .. " times asked") w.sits = nil
end)

-- Given back when you are far away, the old one stands there until nobody looks: a second one was made beside it.
T.case("you come back before the old one is cleared away: that one is yours again", function()
  begin(1000, 0) local stays, back = true, 0
  T.fakeVh("release", function(e) w.released = w.released + 1 if not stays then w.cars[e].gone = true end return true end)
  T.fakeVh("take_back", function(e) if not stays or w.cars[e].gone then return false, "gone" end back = back + 1 return true end)
  local a = parked("sultan") local e, made = Y.of(a).e, w.made
  w.cars[e].body = 0.8 T.wait(1100) go(2000.0) T.till(3000, function() return not Y.stands(a) end) T.ok("far away: given back, and it still stands there", w.released == 1 and w.cars[e].gone == nil, w.released)
  go(20.0) local o = here(a)
  T.ok("back again: the same one, no second one beside it", o ~= nil and o.e == e and w.made == made and back == 1 and T.notices() == "", w.made - made .. " made, " .. back .. " taken back")
  T.wait(1200) T.ok("with its dents, where it was", Y.of(a) == o and o.body == 0.8 and S.far(a.at, at(30.0)) < 1, o and o.body)
  go(2000.0) T.till(3000, function() return not Y.stands(a) end) T.ok("and given back once more", w.released == 2, w.released)
  stays = false w.cars[e].gone = true go(20.0) o = here(a) T.ok("cleared away meanwhile: a new one", o ~= nil and o.e ~= e and w.made == made + 1, w.made - made .. " made")
  stays = true e = o.e go(2000.0) T.till(3000, function() return not Y.stands(a) end) w.cars[e].x = 60.0 go(20.0) o = here(a)
  T.ok("somebody drove off in it: that one is not taken back", o ~= nil and o.e ~= e and back == 1, back .. " taken back")
end)

T.case("a car you cannot reach", function()
  begin(1000, 100000) places({WORKSHOP})
  local a = parked("sultan") w.sits = Y.of(a).e w.cars[w.sits].wet = 0.9 T.wait(1100) go(w.cars[w.sits].x) w.sits = nil T.mark() T.wait(1100)
  T.ok("left in the water: it says what to do", a.sunk and T.told("in the water") and Y.where(a) == "in the water, Test Beach", Y.where(a))
  local had = walletAndBank() use("forecourt", "m:" .. a.id, "Have it recovered") settled() T.wait(1100)
  T.ok("to a workshop, for a fee", walletAndBank() == had - H.lost.towFee(a) and Y.where(a) == "ready in 3 min, Lowballers Customs" and a.sunk == nil and not Y.stands(a), Y.where(a))
  played(200) go(1450.0) T.ok("there it stands", here(a) ~= nil and not a.sunk, "")
  local b = own("bison", {at = at(1500.0, 50.0)}) for i = 1, 3 do local o = here(b) w.cars[o.e].z = -40.0 T.wait(1200) end T.wait(2300)
  T.ok("three times through the ground: no more, and what to do", not Y.stands(b) and T.told("cannot be reached") and b.at.z == 5.0, T.notices())
  H.lost.steal(b) had = walletAndBank() T.ok("they come to an empty place: it costs nothing", H.lost.tow(b) == "It was stolen. Report it first" and b.stolen.seen and walletAndBank() == had, "")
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
  press("Talk to Otis") T.ok("the seller has five answers for you", w.talk and #w.talk.options == 5, w.talk and #w.talk.options)
  w.talk.on_answer("why") T.wait(400) T.ok("why it is for sale, once", o.why and T.told("Otis: ") and w.talk.options[4].why == "You have asked that" and item("forecourt", "u:x1", "Otis: ") ~= nil, T.notices())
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
  T.ok("sold: the car is gone, the money there", #Y.cars == 0 and walletAndBank() > before and #T.need("live", "=yard") == 0, "$" .. walletAndBank() - before)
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
  w.mission, w.wanted = false, 2
  T.ok("nor while the police are after you, and it says so", Y.view(o, "Otis", {}) == "Not while the police are after you", tostring(Y.view(o, "Otis", {})))
  w.wanted = 0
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
  T.ok("and asked what is wrong with it", T.sent("car_facts_ask") == 1, "")
  T.emit("car_facts", {id = 7, faults = {"frame", "gears", "nonsense"}}) T.wait(60)
  T.ok("the same car has the same faults here", Y.cars[1].faults and #Y.cars[1].faults == 2 and C.fault("gears") ~= nil, "")
  local plain = 0 for day = 1, 60 do for _, o in ipairs(C.offers(day)) do for _, f in ipairs(o.faults) do if f == "gears" then plain = plain + 1 end end end end
  T.ok("our own offers never have that one", plain == 0, plain .. "")
end)

T.case("the desk for the dealers", function()       -- the whole of it, with loads and instalments to the end: tests/land_test.lua
  begin(1000, 200000)
  T.emit("garage_ask", {classes = {"every", "nonsense"}}) T.wait(60)
  local n, g = T.sent("garage")
  T.ok("the garage, the new cars and the terms of the bank", n == 1 and #g.shop > 10 and g.terms.down == 0.2 and #g.terms.loan == 3 and #g.cars == 0, n .. " answers")
  local old = own("bison")
  T.emit("garage_show", {id = "d1", seller = "Mei", car = {model = "sultan", name = "Sultan", faults = {"tank"}, hidden = {"tank"}}}) T.wait(300)
  local _, v = T.sent("garage_view") local o = stands()
  T.ok("their car stands there, without anybody of ours", v.what == "here" and o.kind == "view" and o.seller == nil, v.what)
  T.emit("garage_buy", {id = "d1", from = "car-dealer", car = {model = "sultan", name = "Sultan", faults = {"tank"}, hidden = {"tank"}}, price = 30000, sum = 12345}) T.wait(60)
  local _, s = T.sent("garage_state") T.ok("another sum than ours: no", s.state == "failed" and s.why:find("price has changed", 1, true) and #Y.cars == 1, s.why)
  local off = F.dealer(old)
  T.emit("garage_buy", {id = "d1", from = "car-dealer", car = {model = "sultan", name = "Sultan", faults = {"tank"}, hidden = {"tank"}}, price = 30000, sum = 30000 - off, swap = old.id, off = off})
  T.till(8000, function() local _, now = T.sent("garage_state") return now and now.state == "yours" end) T.wait(100)      -- not settled(): the bank is asked a frame later
  local new = Y.cars[1]
  T.ok("the old one gone, the new one there, the difference paid", #Y.cars == 1 and new.model == "sultan" and walletAndBank() == 201000 - 30000 + off and Y.stands(new), "$" .. walletAndBank())
  T.ok("what is hidden costs nothing yet, and nobody sees it", C.repair(new) == 0 and item("forecourt", "m:" .. new.id, "The tank leaks") == nil, "")
  new.hiddenAt = 0 w.sits = w.last H.garage.tick() T.wait(60)
  T.ok("on the road it shows", new.hidden == nil and T.sent("garage_found") == 1 and C.repair(new) > 0 and item("forecourt", "m:" .. new.id, "The tank leaks") ~= nil, "")
  T.emit("garage_do", {car = new.id, act = "fix", fault = "tank"}) T.wait(60) T.ok("put right on the house", new.faults == nil, "")
  new.faults = {"tyres", "engine"} T.emit("car_fixed", {key = tostring(Y.of(new).key), faults = {"tyres"}, sum = 160}) T.wait(60)
  T.ok("a workshop of Car care: new tyres here as well, and the money counts", #new.faults == 1 and new.faults[1] == "engine" and new.spent == 160, tostring(new.spent))
  w.sits = nil
  T.mark() use("forecourt", "m:" .. new.id, "To a dealer") T.wait(100) local _, gone = T.sent("garage_gone")
  T.ok("sold: whoever sold it to you hears of it", gone and gone.ref == "d1" and gone.why == "sold", gone and gone.why)
  Y.back(new)
  H.kept.car({car = new, swap = old.id})
  local e = H.receipts.list[#H.receipts.list] T.ok("written down for an older save, with the one you gave", e and e.kind == "car" and e.data.swap and e.data.swap.id == old.id, e and e.what)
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

local function word(limits, more)                -- a lot with people in the room: nervous, proud, cool, sly
  local l, ids = lot(limits, more), {"quill", "boone", "sato", "pruitt"}
  for i, b in ipairs(l.bidders) do b.who, b.name = ids[i], H.faces.name(ids[i]) end
  return l
end
local function dice(v) local was = math.random math.random = function(a, b) if not a then return v end return b and a or 1 end T.later(function() math.random = was end) end
T.case("the bidders are people", function()
  begin(0, 90000) local P = H.faces
  local d, twice, known = H.dice(77), 0, 0
  for _ = 1, 200 do local seen = {} for _, b in ipairs(G.make(d, {model = "sultan", name = "Sultan", state = 80, miles = 1000}, 1).bidders) do if seen[b.who] then twice = twice + 1 end seen[b.who] = true known = known + (P.name(b.who) == b.name and 1 or 0) end end
  T.ok("nobody sits in one lot twice, everybody has a name", twice == 0 and known >= 600, twice .. " twice, " .. known .. " named")
  local l = word({9000, 8000, 7500, 12000})
  T.ok("the page of the lot names them", item("gavel", "l:500", "Marta Quill") ~= nil and item("gavel", "l:500", "Dale Pruitt").open == "b:500:4", "")
  use("gavel", "b:500:2", "Ask what it is worth") T.ok("the proud one says what is so", l.bidders[2].asked == 8000 and T.told("Harlan Boone: I would go to $8,000"), T.notices())
  use("gavel", "b:500:4", "Ask what it is worth") T.ok("the sly one says far less", l.bidders[4].asked == 8500, "$" .. l.bidders[4].asked)
  T.ok("once a lot", use("gavel", "b:500:4", "Ask what it is worth") == "You have tried that", "") T.ok("one talk does not show a temper", P.knows("pruitt") == "You have talked once", P.knows("pruitt")) P.of("pruitt").met = 2 T.ok("the second does", P.knows("pruitt"):find("Sly", 1, true) ~= nil, P.knows("pruitt"))
  T.near("odds of a bluff: the nervous one", G.odds(l, 1), 0.6, 0.001) T.purse(0, 100) T.near("without the money hardly", G.odds(l, 1), 0.35, 0.001) T.purse(0, 90000)
  dice(0.0) use("gavel", "b:500:1", "Say you go as high") T.ok("believed: out of the lot", l.bidders[1].out and T.need("want", "=gavel")(l, 1) == nil, T.notices())
  dice(0.99) use("gavel", "b:500:2", "Say you go as high") T.ok("seen through: the proud one goes further", l.bidders[2].limit == 8480 and not l.bidders[2].out, "$" .. l.bidders[2].limit)
  T.ok("two bluffs, then nobody listens", G.bluff(l, 3) == "Nobody in the room listens to you any more", "") T.ok("no deal with a stranger", G.deal(l, 3) == "You do not know each other well enough", "")
  T.shot("the lot with its bidders") toEnd(l) T.ok("the lot goes to whoever is left and would pay the most", l.who == 4 and l.high < 9500, l.who .. " for $" .. l.high) T.ok("big words and no car: remembered", P.of("quill").cold == 1 and P.of("quill").trust == -1 and item("gavel", "", "Sultan").sub == "went to Dale Pruitt", tostring(P.of("quill").cold))
  l = word({9000}) dice(0.5) T.ok("the next bluff is worth less", G.odds(l, 1) < 0.4, G.odds(l, 1)) l = word({9000, 8000}, {who = 1, high = 7000}) T.ok("nobody who leads walks away", G.bluff(l, 1) == "Leads: nobody walks away from that", "")
  l = word({9000, 8000}, {mine = 77}) T.ok("no bluff for your own car, a question yes", G.bluff(l, 1) == "Not for your own car" and G.ask(l, 1) == nil and item("gavel", "b:500:1", "Say you go") == nil, "")
end)

T.case("a promise in the auction", function()
  begin(0, 90000) local P = H.faces P.of("sato").trust = 2
  local l = word({7600, 7700, 14000}) T.ok("somebody who likes you leaves it to you", G.deal(l, 3) == nil and l.bidders[3].out and P.of("sato").owe == 500, T.notices())
  G.offerBid(l, 15000) toEnd(l) T.ok("so it is cheaper", l.who == -1 and l.high <= 8300, "$" .. l.high) T.wait(1200) settled() local _, mail = T.sent("mail") T.ok("the letter tells who would have gone further", mail and mail.text:find("Ken Sato would have gone as far as $14,000", 1, true) ~= nil and mail.from == "market", mail and mail.text)
  l = word({9000, 9000, 9000}, {no = 501}) toEnd(l) T.ok("kept: you stayed out of the next one", P.of("sato").owe == nil and P.of("sato").trust == 3 and T.told("You kept your word"), tostring(P.of("sato").trust))
  l = word({9000, 9000, 9000}, {no = 502}) G.deal(l, 3) l = word({9000, 9000, 9000}, {no = 503}) T.mark() G.offerBid(l, 7000) T.ok("broken: angry, and it goes further", P.of("sato").owe == nil and P.of("sato").trust == -1 and l.bidders[3].limit == 9540 and T.told("So much for your word"), tostring(P.of("sato").trust))
  P.of("sato").trust = -3 T.ok("and does not talk to you", G.ask(l, 3) == "Does not talk to you", "") T.purse(0, 20000) l = word({7600}, {no = 504}) G.offerBid(l, 15000) toEnd(l) l = word({7600}, {no = 505}) T.ok("what you have won and not paid counts", G.offerBid(l, 15000) == "Not enough money for all your bids", "")
  -- nobody gets rich by it: every rival out, the lot at its reserve, sold there again
  begin(0, 2000000) local got, paid, dice2 = 0, 0, H.dice(9) T.fakeVh("note", function() return true end)
  for i = 1, 60 do
    local a = G.make(dice2, {model = "sultan", name = "Sultan", state = 80, miles = 1000}, H.live() + 60) clear(G.state.list) G.state.list[1] = a for _, b in ipairs(a.bidders) do b.out = true end G.offerBid(a, a.value) toEnd(a) clear(B.due())
    if a.who == -1 then
      clear(Y.cars) local car = own("sultan", {state = 80, miles = 1000, paid = a.high}) G.offer(car) local s = G.state.list[1] toEnd(s) paid, got = paid + a.high, got + (s.high > 0 and s.high * .95 or 0) clear(T.need("owed", "=book"))
    end
    if i % 10 == 0 then T.wait(50) end
  end
  T.ok("every rival gone and sold there again: a loss", paid > 0 and got < paid, string.format("paid %.0f, got %.0f", paid, got))
end)

T.case("in a cell", function()
  begin(1000, 0) T.emit("custody", {on = true}) T.wait(60) T.ok("nobody shows you a car", Y.view({model = "sultan", name = "Sultan"}, "Otis", {}) == "Not while you are locked up", "") T.emit("custody", 5) T.emit("custody", {on = false}) T.wait(60) T.ok("and then again", H.locked == false, "")
end)

T.case("told once, with sender and time", function()
  begin(0, 1000) B.give(9000, {text = "a car sold"}) local was = T.need("bank", "=book") T.set("bank", function() return 1000 end, "=book") T.later(function() T.set("bank", was, "=book") end)
  T.fakeVh("bank_add", function() return true end) T.mark() T.wait(1300) T.ok("asked for, not there: nothing is told", B.busy() and T.sent("income") == 0, T.sent("income") .. " times")
  T.set("till", 0, "=book") T.wait(1200) T.ok("it stays owed", B.owed() == 9000 and T.sent("income") == 0, "$" .. B.owed())
  T.set("bank", function() return T.need("deal", "=book") and T.need("deal", "=book").from + 9000 or 1000 end, "=book") T.set("nextGive", 0, "=book") T.till(4000, function() return T.sent("income") > 0 end) T.wait(1200)
  local n, v = T.sent("income") T.ok("there at the second try: told once", n == 1 and v.from == "market" and v.what == "a car sold" and v.t == S.minute() and B.owed() == 0, n .. " times")
end)

T.case("what Car care tells of your car", function()
  begin(0, 1000) clear(G.state.list)
  local car, key = own("sultan"), tostring(T.need("_ENV").vh.find_model("sultan"))
  local function tells(km, crashes, services) T.emit("car_life", {key = key, km = km, crashes = crashes, services = services, worth = .8, model = "Sultan"}) T.wait(60) end
  local clean = C.value(car) T.ok("nobody tells anything: the price as ever", clean == C.value({model = "sultan", state = 100, miles = 0}), "$" .. clean)
  tells(300, 4, 0) T.ok("what was before you bought it does not count", C.value(car) == clean and car.life.before.crashes == 4, "$" .. C.value(car))
  car.at, car.pick = at(30.0), nil here(car) tells(310, 7, 0) T.ok("three crashes: 9 % less", C.value(car) == C.rounded(clean / 1 * .91) or math.abs(C.value(car) / clean - .91) < .02, C.value(car) / clean)
  T.ok("the page says why", item("forecourt", "m:" .. car.id, "What it went through counts: 3 crashes: 9 % less.") ~= nil, "") T.ok("and the auction", tostring(item("gavel", "sell", "Sultan").sub):find("3 crashes: 9 % less", 1, true) ~= nil, tostring(item("gavel", "sell", "Sultan").sub))
  tells(470, 4, 2) T.ok("looked after: 3 % more", math.abs(C.value(car) / clean - 1.03) < .02, C.value(car) / clean)
  tells(900, 40, 0) T.ok("23 % less at the most", math.abs(C.value(car) / clean - .77) < .02, C.value(car) / clean)
  G.offer(car) local l = G.state.list[1] T.ok("the bidders know it", l and l.past and l.value < clean * .8, l and tostring(l.past) .. ", $" .. l.value) clear(G.state.list) car.lot = nil
  T.emit("car_life", 5) T.emit("car_life", {km = 3}) T.wait(60) T.ok("nonsense breaks nothing", car.life.crashes == 36, tostring(car.life.crashes))
end)

T.case("a car is taken for a debt", function()
  begin(0, 1000)
  local a, b, c = own("sultan", {paid = 9000}), own("cheetah2", {paid = 60000}), own("sultan", {paid = 9000, loan = {each = 100, n = 3, from = 1}})
  T.mark() T.emit("seize_ask", {id = "x", sum = 3000}) T.wait(60) local n, v = T.sent("seized")
  T.ok("the cheapest that covers it, never a financed one", n == 1 and v.id == "x" and v.sum == F.dealer(a) and Y.byId(a.id) == nil and Y.byId(b.id) and Y.byId(c.id), tostring(v and v.name))
  T.mark() T.emit("seize_ask", {id = "y", sum = 900000}) T.wait(60) n, v = T.sent("seized") T.ok("a larger debt: the dearest", n == 1 and Y.byId(b.id) == nil, tostring(n))
  T.mark() T.emit("seize_ask", {id = "z", sum = 100}) T.emit("seize_ask", {sum = 5}) T.emit("seize_ask", "x") T.wait(60) T.ok("nothing left to take: no answer", T.sent("seized") == 0 and #Y.cars == 1, "") clear(Y.cars)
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
  local car = parked("sultan")
  use("gavel", "sell", "Sultan")
  local l = G.state.list[1]
  T.ok("your car is at the auction, not on the road", car.lot == true and not Y.stands(car) and l and l.mine == car.id, "")
  T.ok("you cannot bid for it or sell it twice", G.offerBid(l, 9e5) == "It is your own car" and Y.where(car) == "at the auction house" and G.offer(car) == "It stands at the auction house", "")
  toEnd(l) T.wait(3500)
  T.ok("sold: you get 95 % of the bid", #Y.cars == 0 and walletAndBank() == 1000 + math.floor(l.high * 0.95), "$" .. walletAndBank() - 1000 .. " of $" .. l.high)
  local _, inc = T.sent("income") T.ok("a sale for Economy", inc and inc.kind == "sale", inc and inc.kind)
  car = own("sultan") T.set("reserve", 3, "=gavel") T.later(function() T.set("reserve", 1, "=gavel") end) G.offer(car) l = G.state.list[1]
  for _, b in ipairs(l.bidders) do b.limit = l.start end toEnd(l)
  T.ok("below your reserve it comes back", #Y.cars == 1 and car.lot == nil and T.told("pick-up place") and Y.lives(car) == "none", T.notices())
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

local function coinsOf() return T.need("mine", "=conch")() end      -- the coins and orders of the one who is played
T.case("buying and selling the coin", function()
  begin(10000, 100000)
  local c = K.data
  use("conch", "", "Buy ")                       -- $500
  local units = coinsOf().units
  T.ok("$500 out of the wallet, 1.5 % less in coins", T.purse() == 9500 and units == math.floor(500 * 0.985 / 40 * 1000), units .. " thousandths")
  T.ok("a deposit, no shopping", T.sent("untaxed") == 1 and select(2, T.sent("untaxed")).amount == -500, "")
  T.ok("up to nothing: too little", K.buy(0.01) ~= nil and coinsOf().units == units, "")
  local why = K.buy(25000) settled()
  T.ok("$25,000 out of the account", why == nil and select(2, T.purse()) == 75000 and T.purse() == 9500 and coinsOf().units == units + math.floor(25000 * 0.985 / 40 * 1000), "$" .. select(2, T.purse()))
  local all, had = coinsOf().units, walletAndBank() T.mark()
  use("conch", "sell", "All of them") T.wait(3500)
  T.near("at once sold again: both fees are gone", walletAndBank() - had, 25500 * 0.985 * 0.985, 3)
  T.ok("no coins left, none sold twice", coinsOf().units == 0 and coinsOf().spent == 0 and K.sell(all) == "Too little to sell" and T.sent("income") == 0, coinsOf().units)
  c.price, coinsOf().units = 3.5, 12345 T.need("fold", "=conch")()
  T.ok("ten old ones become one, worth the same", c.price == 35.0 and coinsOf().units == 1234 and T.told("Ten old Conches"), coinsOf().units)
  c.price = 5000.0 T.need("fold", "=conch")()
  T.ok("and one becomes ten", c.price == 500.0 and coinsOf().units == 12340, coinsOf().units)
end)

T.case("limit orders and news of the coin", function()
  begin(10000, 0)
  local c = K.data
  local orders = T.need("orders", "=conch")
  use("conch", "orders", "Buy at") use("conch", "orders", "I want to", 1)
  T.ok("nothing to sell yet", use("conch", "orders", "Sell all at") == "You hold none", "") use("conch", "orders", "I want to", 1)
  local at = coinsOf().orders[1].at
  T.near("5 % below", at, 38, 0.001)
  orders() T.ok("not yet, and nothing is paid", #coinsOf().orders == 1 and T.purse() == 10000, "$" .. T.purse())
  c.price = 30.0 orders()
  T.ok("bought at the price of that moment", #coinsOf().orders == 0 and T.purse() == 9500 and coinsOf().units == K.unitsFor(500, 30.0), coinsOf().units)
  K.order("sell", 33, coinsOf().units) c.price = 34.0 orders() T.wait(1500)
  T.ok("and sold", coinsOf().units == 0 and T.purse() == 9500 + K.dollarsFor(K.unitsFor(500, 30.0), 34.0), "$" .. T.purse())
  T.purse(0, 0) K.order("buy", 50, 1000) orders()
  T.ok("without money it falls through, no debt", #coinsOf().orders == 0 and coinsOf().units == 0 and T.told("fell through"), T.notices())
  for _ = 1, 6 do c.last = K.order("buy", 1, 100) end
  T.ok("five are the most", #coinsOf().orders == 5 and c.last == "Five orders are the most", #coinsOf().orders)
  T.emit("headlines", {list = {{text = "A race closes the bridge"}}}) T.wait(100)
  coinsOf().units, coinsOf().orders = 1000, {}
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
  T.ok("without the part Needs nothing is sold", use("larder", "s:kitchen", "Order it") == "Switch on the part Needs, it keeps the kitchen", "")
  kitchen(true) use("larder", "s:kitchen", "Order it")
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
  shop("bag", {Water = 3, Gauze = 1}) use("larder", "s:bag", "Order it")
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
  T.ok("the driver has a word to say, and stays for it", w.talk and #w.talk.options == 3 and T.sent("service_done") == 0, w.talk and w.talk.name) local name = w.talk.name T.mark() w.talk.on_answer("tip")
  T.wait(100) local _, spent = T.sent("expense") T.ok("a tip: booked, and remembered", T.purse() == 465 and L.state.tips[name] == 1 and spent.kind == "people" and spent.from == "market" and spent.t ~= nil, "$" .. T.purse())
  T.ok("the driver may go, nothing twice", T.sent("service_done") == 1 and not press("Take your shopping") and T.purse() == 465, "$" .. T.purse())
  shop("bag", {Water = 2}) use("larder", "s:bag", "Order it") played(160) L.tick(vh.ticks()) T.wait(1900)
  T.ok("nobody answers: a box beside you", w.box ~= nil and T.told("stands beside you") and L.state.orders[1].state == "box", T.notices())
  w.at = {x = 300.0, y = 0.0, z = 5.0} L.tick(vh.ticks()) T.till(2000, function() return w.cars[w.box].gone end)      -- the box goes a moment after the order
  T.ok("you walk off: it comes again", #L.state.orders == 1 and L.state.orders[1].state == "packing" and w.cars[w.box].gone, L.state.orders[1].state)
  played(100) H.cfg.rider = false L.tick(vh.ticks()) T.wait(300) w.full = true local had = T.purse() press("Take your shopping") T.wait(1500)
  T.ok("what the bag refuses is paid back", T.purse() == had + 4 and #L.state.orders == 0, "$" .. T.purse() - had)
  L.state.orders[1] = {no = 90, shop = "bag", list = {water = 1}, sum = 4, state = "coming", ready = 0} L.state.orders[2] = {no = 91, shop = "bag", list = {water = 1}, sum = 4, state = "box", ready = 0}
  T.emit("player_spawned", {}) T.wait(60)
  T.ok("saved on the road or as a box: after a load both are packed again", L.state.orders[1].state == "packing" and L.state.orders[2].state == "packing", L.state.orders[1].state) table.remove(L.state.orders) table.remove(L.state.orders)
  w.noGoods = true T.set("known", nil, "=larder") shop("kitchen", {}) T.need("basket", "=larder").bag.water = 1
  T.ok("nothing is sold while the list is still read", use("larder", "s:bag", "Order it") == "The game's list of goods is still being read", "")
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
  own("sultan", {loan = {each = 500, n = 4, from = 1}}) own("bison", {state = 40, faults = {"tank"}, at = {x = 1, y = 1, z = 1, h = 0}}) own("banshee", {wreck = true}) own("sultan", {at = at(900.0), stolen = {day = 1, live = 0, seen = true}}) own("bison", {at = at(950.0), sunk = true})
  coinsOf().units = 5000 K.order("sell", 90, 100) K.data.news = {text = "Something happened", by = -7.2}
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

-- In the game: which cars have a tracker from the factory? The app shows what this finds out. First those that drive around, then the cars of the
-- list, one after the other: made out of sight, read, gone. As many as fit into the time; each run begins where the last one ended.
T.case("real cars with a tracker", function()
  if T.rehearsal then return T.skip("real cars with a tracker", "only in the game") end
  if vh.mission() ~= false then return T.skip("real cars with a tracker", "not in a mission") end
  local R = H.tracker
  local function kindOf(e)
    local list, whole = vh.vehicle_parts(e)
    if type(list) ~= "table" or not whole then return nil end
    for _, id in ipairs(list) do if R.FACTORY[id] then return string.format("%X", id) end end
    return "none"
  end
  local seen, with, read, till = {}, {}, 0, vh.ticks() + 40000
  while vh.ticks() < till and read < 60 do
    for _, e in ipairs(vh.nearby_vehicles(120, 32) or {}) do
      if not seen[tostring(e)] then              -- each answer of the game is a new object
        seen[tostring(e)] = true
        local kind = kindOf(e)
        if kind then read = read + 1 if kind ~= "none" then with[#with + 1] = tostring(vh.model_name(vh.model_key(e) or 0)) .. " " .. kind end end
      end
    end
    T.wait(1000)
  end
  T.value("cars in the street that were read", read) T.value("of them with a tracker", #with .. ": " .. table.concat(with, ", "):sub(1, 900))
  local from = tonumber(vh.store.get("tracker_test", 0)) or 0
  local done, have, none, failed = 0, {}, {}, 0
  till = vh.ticks() + 170000
  while vh.ticks() < till and done < #C.list and failed < 5 do
    local r = C.list[from % #C.list + 1]
    from, done = from + 1, done + 1
    local at, h = Y.spot(S.pos(S.me()), 60, 110)
    local key = S.model(r.model)
    local e = at and key and vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.5}, h)
    if e and e ~= 0 then
      failed = 0
      T.wait(500)
      local kind = kindOf(e)
      if kind and kind ~= "none" then have[#have + 1] = r.model .. " " .. kind elseif kind then none[#none + 1] = r.model end
      vh.delete(e)
    else failed = failed + 1 end
    T.wait(200)
  end
  vh.store.set("tracker_test", from % #C.list)
  T.value("cars of the list that were made", done .. " of " .. #C.list)
  T.value("with a tracker from the factory", #have .. ": " .. table.concat(have, ", "):sub(1, 1500)) T.value("without", #none .. ": " .. table.concat(none, ", "):sub(1, 1500))
  T.look(#have > 0 and "some cars have a tracker from the factory" or "no car of the list had one: then the app is for fitted ones only", "")
end)

-- In the game: a car sold worn gets an engine as low as 0.42 of the game's. Car care noted on 2026-12-22 that below 0.9 the engine was dead one
-- frame later. The same car at five values: what the game keeps, whether it runs, and whether somebody drives off in it.
T.case("does a worn car start", function()
  if T.rehearsal then return T.skip("does a worn car start", "only in the game") end
  if vh.mission() ~= false then return T.skip("does a worn car start", "not in a mission") end
  local N = vh.native
  local key, who = S.model(C.list[1].model), vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00")
  local bad = {}
  -- a car that stands gets a second try: at 17:59 on 2026-12-25 the one at 0.6 did not move, but those at 0.42 and 0.25 drove
  local function try(part, last)
    local at, h = Y.spot(S.pos(S.me()), 25, 90)
    local e = at and key and vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.5}, h)
    local again = false
    if not e or e == 0 then T.value("engine at " .. part, "no car") else
      T.wait(1200)
      local full = N("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", e) or 0
      S.engine(e, full * part)
      T.wait(100) local soon = N("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", e) or -1
      T.wait(1500) local later = N("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", e) or -1
      local p = who and vh.spawn_ped(who, {x = at.x + 2, y = at.y + 2, z = at.z + 0.5}, 0)
      local ran, moved = nil, -1
      if p and p ~= 0 then
        T.wait(700) N("PED::SET_PED_INTO_VEHICLE", p, e, -1) T.wait(300)
        N("VEHICLE::SET_VEHICLE_ENGINE_ON", e, true, true, false)
        N("TASK::TASK_VEHICLE_DRIVE_WANDER", p, e, 12.0, 786603, false)
        local from = S.pos(e)
        T.wait(6000) moved = S.far(from, S.pos(e)) ran = moved > 5
      end
      T.value("engine at " .. part, string.format("whole %.3f, after 0.1 s %.3f, after 1.6 s %.3f, engine runs %s, drove %.0f m", full, soon, later, tostring(N("_UNNAMED::_0xD33613CFE552CF8A", e)), moved))
      again = ran ~= true and not last
      if not again and part >= 0.42 and (ran ~= true or math.abs(later - full * part) > 0.05) then bad[#bad + 1] = tostring(part) end
      if p and p ~= 0 then vh.delete(p) end
      vh.delete(e)
    end
    T.wait(300)
    return again
  end
  for _, part in ipairs({1.0, 0.75, 0.6, 0.42, 0.25}) do if try(part) then try(part, true) end end
  T.game("every value the market sets still starts, and the game reads it like that", #bad == 0, table.concat(bad, ", "))
end)

T.case("an older save: what is undone", function()                -- how a load is told and asked about: parts/car-trade/test.lua
  local R = H.receipts local function empty() for i = #R.list, 1, -1 do R.list[i] = nil end end T.later(empty)
  local function kinds() local t = {} for i, e in ipairs(R.list) do t[i] = e.kind .. " " .. e.sum end return table.concat(t, ", ") end
  local function undo(from) for i, e in ipairs(R.list) do if i >= (from or 1) then e.open, e.unpaid = true, true end end T.emit("purchases_answer", {how = "undo"}) T.wait(100) end
  begin(3000, 1000000) empty() local o = H.cars.list[1] F.buy(o) settled() T.ok("a new car: written down when the account shows it", #Y.cars == 1 and kinds() == "car " .. o.price, kinds()) undo() T.ok("undone: gone", #Y.cars == 0 and #R.list == 0, kinds())
  local car = own(o.model, {name = o.name, state = 40, faults = {brakes = true}, paid = 9000, loan = {n = 4, each = 500, from = 1}}) empty()
  B.pay(2000, {kind = "payoff", id = car.id, text = "Car paid off"}) settled() T.need("fix", "=forecourt")(car) settled() T.ok("paid off and put right", car.loan == nil and car.state == 100 and #R.list == 2, kinds())
  undo(2) T.ok("only the workshop", car.state == 40 and car.faults.brakes and car.loan == nil and #R.list == 1, kinds()) undo() T.ok("and the instalments go on", car.loan and car.loan.n == 4, kinds())
  car.loan = nil T.need("sell", "=forecourt")(car) T.till(15000, function() return B.owed() == 0 and not B.busy() end) T.wait(100) T.ok("sold, once the money is there", #Y.cars == 0 and #R.list == 1 and R.list[1].sum < 0, kinds()) undo() T.ok("undone: it is in the list again", #Y.cars == 1 and Y.cars[1].id == car.id, kinds())
  empty() K.buy(1000) settled() local units = coinsOf().units T.ok("the coin", units > 0 and kinds() == "coin 1000", kinds()) K.sell(units) T.till(15000, function() return B.owed() == 0 and not B.busy() end) T.wait(100) T.ok("sold again", coinsOf().units == 0 and #R.list == 2, kinds())
  undo(2) T.ok("only the sale undone: you hold them", coinsOf().units == units, tostring(coinsOf().units)) undo() T.ok("and none", coinsOf().units == 0 and #R.list == 0, tostring(coinsOf().units))
end)

-- ------------------------------------------------------------------------------------------------ the money, once more
T.case("a payment given up and tried again", function()      -- the same sum a second time is not the first one coming late
  begin(0, 200000)
  local r, bank, asked = C.get("sultan"), 200000, 0
  T.fakeVh("bank", function() return bank end)
  T.fakeVh("bank_take", function() asked = asked + 1 return true, "asked" end)
  use("forecourt", "n:sultan", "Buy for") T.set("till", vh.ticks() - 1, "=book") B.tick(vh.ticks())
  T.ok("given up: no car, and the bank may still book it", #Y.cars == 0 and not B.busy() and T.get("late", "=book") ~= nil, #Y.cars .. " cars")
  T.mark() use("forecourt", "n:sultan", "Buy for") bank = 200000 - r.price B.tick(vh.ticks())
  T.ok("bought again: that booking is the new one, and nothing goes back", #Y.cars == 1 and asked == 2 and T.sent("untaxed") == 0 and not B.busy(), T.sent("untaxed") .. " given back, " .. #Y.cars .. " cars")
  bank = 200000 - 2 * r.price B.tick(vh.ticks())
  local n, back = T.sent("untaxed") T.ok("the old one comes after all: that one goes back", n == 1 and back.amount == -r.price and T.get("late", "=book") == nil, n .. " times")
  B.tick(vh.ticks()) T.ok("once", T.sent("untaxed") == 1 and #Y.cars == 1, T.sent("untaxed") .. " times")
end)

T.case("each pays their own: the bidder, the seller, and who got the tip", function()
  begin(100, 50000)
  local who = 1
  T.fakeVh("model_key", function(e) return w.cars[e] and w.cars[e].key or who end)
  local l = lot({8000}) G.offerBid(l, 12000)
  who = 2 toEnd(l)
  local due = B.due()[1]
  T.ok("the hammer falls while you are the other one: the bidder owes it", l.over and l.who == -1 and due ~= nil and due.who == "1", due and tostring(due.who))
  B.tick(vh.ticks()) T.wait(60)
  T.ok("the other one's money stays where it is", select(2, T.purse()) == 50000 and #B.due() == 1 and #Y.cars == 0, "$" .. select(2, T.purse()))
  who = 1 B.tick(vh.ticks()) settled()
  T.ok("you are the bidder again: paid once", #B.due() == 0 and #Y.cars == 1 and select(2, T.purse()) == 50000 - l.high, "$" .. 50000 - select(2, T.purse()))
  clear(Y.cars) local car = own("sultan") G.offer(car) l = G.state.list[1] who = 2 toEnd(l)
  local o = T.need("owed", "=book")[1]
  T.ok("sold while you are the other one: the money waits for the seller", l.over and o ~= nil and o.who == "1", o and tostring(o.who))
  local had = walletAndBank() B.tick(vh.ticks() + 20000) T.wait(60) T.ok("and is not paid to the other one", B.owed() > 0 and not B.busy() and walletAndBank() == had, "$" .. walletAndBank() - had)
  clear(T.need("owed", "=book")) who = 1
  local seen T.fakeVh("note", function(v) if type(v) == "table" and v.kind == "receipt" then seen = v end return true end)
  T.ok("a tip", H.faces.tip("Sam", 5) == nil and T.purse() == 95, "$" .. T.purse())
  T.ok("its receipt names who got it", seen ~= nil and seen.title == "Sam", seen and tostring(seen.title))
end)

T.case("money that did not go through, a car with a payment on its way, and the store", function()
  begin(100, 5000)
  B.give(300, {text = "small"}) B.tick(vh.ticks())
  T.ok("into the wallet", B.owed() == 0 and T.purse() == 400 and T.sent("income") == 1, "$" .. T.purse())
  T.purse(100, 5000) T.emit("ledger_new", {id = 1, mod = "market", pot = "cash", sum = -300, why = "did not go through"}) T.wait(60)
  T.ok("the game says that it did not book it: owed again", B.owed() == 300, "$" .. B.owed())
  T.emit("ledger_new", {id = 2, mod = "market", pot = "cash", sum = -300, why = "did not go through"}) T.emit("ledger_new", {id = 3, mod = "economy", pot = "cash", sum = -300, why = "did not go through"}) T.wait(60)
  T.ok("said twice, or of somebody else's money: nothing more", B.owed() == 300, "$" .. B.owed())
  B.tick(vh.ticks() + 20000)
  T.ok("paid again, and Economy hears of it once", B.owed() == 0 and T.purse() == 400 and T.sent("income") == 1, T.sent("income") .. " incomes")
  local car = own("sultan", {state = 60}) T.set("deal", {kind = "fix", id = car.id, sum = 1, from = 0, who = H.who()}, "=book")
  T.ok("a payment for it is on its way: not sold in between", T.need("sell", "=forecourt")(car) == "One moment, the bank is busy" and Y.byId(car.id) == car and B.owed() == 0, "$" .. B.owed())
  car.wreck, car.claim = true, {id = "wreck:1", state = 60}
  T.ok("and not paid out", H.lost.claim(car, "payout") == "One moment, the bank is busy" and Y.byId(car.id) == car, "")
  T.set("deal", false, "=book")
  local own_, count = T.need("_ENV").vh, 0
  local real = own_.store.set own_.store.set = function(k, v) if k == "live" then count = count + 1 end return real(k, v) end T.later(function() own_.store.set = real end)
  T.set("liveSaved", H.live()) played(15) T.wait(1100)
  T.ok("the seconds played are not written every ten seconds", count == 0, count .. " writes")
  played(50) T.wait(1100) T.ok("but once a minute", count == 1, count .. " writes")
end)

-- This one ends the part and starts it again: it has to stay the last.
T.case("switched off with money owed to you: it waits in the store and is paid once", function()
  begin(100, 5000)
  w.mission = true
  B.give(300, {text = "a test sale"}) B.tick(vh.ticks())
  T.ok("in a mission it waits", B.owed() == 300 and T.purse() == 100, "$" .. T.purse())
  T.part("market", false)
  local kept = vh.store.get("market.owed")
  T.ok("switched off: it is in the store, and nothing was paid at the end", type(kept) == "table" and #kept == 1 and kept[1].sum == 300 and T.purse() == 100, "$" .. T.purse())
  local who = tonumber(kept[1].who, 16)
  T.part("market", true) T.fakeVh("mission", function() return false end) T.fakeVh("paused", function() return false end) T.fakeVh("model_key", function() return who end)      -- a new start: the stand-ins are gone
  T.till(4000, function() return T.purse() == 400 end)
  T.ok("on again: there it is, once", T.purse() == 400 and #vh.store.get("market.owed") == 0, "$" .. T.purse() .. ", " .. #vh.store.get("market.owed") .. " still owed")
end)
