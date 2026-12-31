-- Market apps, Car dealers and Car care together, outside the game (plain Lua 5.4): a whole purchase with bargaining, a part exchange and
-- instalments to the last one, a lease, a load in the middle, two characters, and forty days in fast motion. The parts run with their real
-- files against a stand-in "vh": events arrive in the next tick, the bank books a moment later, a load brings the stores and the money
-- back as the menu does. Usage: lua land_test.lua <folder of better-life>
local BUNDLE = arg[1]
local failed, passed = 0, 0
local function expect(ok, text) if ok then passed = passed + 1 else failed = failed + 1 print("FAIL " .. text) end end

-- ------------------------------------------------------------------------------------------------ the world
local W
local function copy(v, path)                     -- as JSON would: a list or texts as keys, nothing else
  if type(v) ~= "table" then assert(type(v) == "string" or type(v) == "number" or type(v) == "boolean" or v == nil, "not for a store: " .. type(v) .. " at " .. path) return v end
  local out, n = {}, #v
  for k, x in pairs(v) do
    assert(type(k) == "string" and n == 0 or math.type(k) == "integer" and k >= 1 and k <= n, "a table that is neither list nor object at " .. path .. "." .. tostring(k))
    out[k] = copy(x, path .. "." .. tostring(k))
  end
  return out
end
local function world()
  return {now = 1000, day = 10, month = 5, hour = 12, who = 11, cash = {[11] = 3000, [22] = 1000}, bank = {[11] = 400000, [22] = 50000}, pending = {}, cars = {}, no = 100, at = {x = 0.0, y = 0.0, z = 5.0}, stores = {}, mods = {}, queue = {}, sent = {}, notes = {}, logs = {}, spawn = true}
end
local function dayOf() return W.day end
local NATIVE = {
  ["PLAYER::PLAYER_PED_ID"] = function() return 1 end, ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return 0 end,
  ["ENTITY::DOES_ENTITY_EXIST"] = function(e) return e == 1 or W.cars[e] ~= nil end, ["ENTITY::IS_ENTITY_DEAD"] = function() return false end,
  ["ENTITY::GET_ENTITY_COORDS"] = function(e) local c = W.cars[e] or e == 1 and W.sits and W.cars[W.sits] or W.at return {x = c.x, y = c.y, z = c.z} end,
  ["ENTITY::GET_ENTITY_HEADING"] = function(e) return W.cars[e] and W.cars[e].h or 0.0 end,
  ["ENTITY::SET_ENTITY_COORDS"] = function(e, p) local c = W.cars[e] if c then c.x, c.y, c.z = p.x, p.y, p.z end end, ["ENTITY::SET_ENTITY_HEADING"] = function(e, h) if W.cars[e] then W.cars[e].h = h end end,
  ["ENTITY::GET_ENTITY_SUBMERGED_LEVEL"] = function(e) return W.cars[e] and W.cars[e].wet or 0.0 end, ["ENTITY::GET_ENTITY_SPEED"] = function() return 0.0 end, ["ENTITY::IS_ENTITY_ON_SCREEN"] = function() return false end,
  ["PED::GET_VEHICLE_PED_IS_USING"] = function() return W.sits end,
  ["VEHICLE::GET_VEHICLE_BODY_HEALTH"] = function(e) return W.cars[e] and W.cars[e].body or 1.0 end, ["VEHICLE::GET_VEHICLE_ENGINE_HEALTH"] = function(e) return W.cars[e] and W.cars[e].engine or 1.0 end,
  ["VEHICLE::SET_VEHICLE_BODY_HEALTH"] = function(e, v) W.cars[e].body = v end, ["VEHICLE::SET_VEHICLE_ENGINE_HEALTH"] = function(e, v) W.cars[e].engine = v end,
  ["VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED"] = function() return 50.0 end, ["MISC::IS_POSITION_OCCUPIED"] = function() return false end,
  ["CLOCK::GET_CLOCK_YEAR"] = function() return 2026 end, ["CLOCK::GET_CLOCK_MONTH"] = function() return 4 + (W.day - 1) // 28 end, ["CLOCK::GET_CLOCK_DAY_OF_MONTH"] = function() return (W.day - 1) % 28 + 1 end,
  ["CLOCK::GET_CLOCK_HOURS"] = function() return W.hour end, ["CLOCK::GET_CLOCK_MINUTES"] = function() return 0 end,
  ["PED::IS_PED_USING_SCENARIO_HASH"] = function() return true end, ["HUD::IS_WAYPOINT_ACTIVE"] = function() return false end,
}
local function hash(t) local h = 7 for i = 1, #t do h = (h * 31 + t:byte(i)) % 2147483647 end return h end
local function emit(name, v) W.queue[#W.queue + 1] = {name, copy(v, name)} W.sent[name] = W.sent[name] or {} table.insert(W.sent[name], v) return true end
local function start(id)
  W.stores[id] = W.stores[id] or {}
  local store, m = W.stores[id], {id = id, timers = {}, on = {}, stops = {}, apps = {}, screens = {}}
  local vh = {native = function(name, ...) return NATIVE[name] and NATIVE[name](...) end, ticks = function() return W.now end, log = function(t) W.logs[#W.logs + 1] = id .. ": " .. t if os.getenv("LAND_LOG") then print(id, t) end end}
  vh.read_file = function(name) local f = io.open(BUNDLE .. "/parts/" .. id .. "/" .. name, "rb") if not f then return nil end local t = f:read("a") f:close() return (t:gsub("\r\n", "\n")) end
  vh.store = {get = function(k, d) local v = store[k] if v == nil then return d end return copy(v, k) end, set = function(k, v) store[k] = copy(v, id .. ":" .. k) end, delete = function(k) store[k] = nil end}
  vh.emit = emit
  vh.on = function(name, f) m.on[name] = m.on[name] or {} table.insert(m.on[name], f) return 1 end
  vh.on_stop = function(f) m.stops[#m.stops + 1] = f end
  vh.every = function(ms, f) m.timers[#m.timers + 1] = {at = W.now + ms, ms = ms, f = f} return #m.timers end
  vh.after = function(ms, f) m.timers[#m.timers + 1] = {at = W.now + ms, f = f} return #m.timers end
  vh.cancel, vh.on_frame, vh.wait = function() end, function() end, function() end
  local NOT = {save_state = false}
  vh.has = function(n) return NOT[n] ~= false end
  vh.save_state = nil
  vh.page = function()
    local p = {}
    function p:settings(list) local t = store["cfg"] or {} for _, e in ipairs(list) do if e.id and t[e.id] == nil then t[e.id] = e.default end end m.cfg = t return t end
    return setmetatable(p, {__index = function() return function() end end})
  end
  vh.cash, vh.bank = function() return W.cash[W.who] end, function() return W.bank[W.who] end
  vh.cash_take = function(s) if W.cash[W.who] < s then return false, "Not enough money" end W.cash[W.who] = W.cash[W.who] - s return true end
  vh.cash_add = function(s) assert(s <= 5000, "the wallet takes 5,000 at a time") W.cash[W.who] = W.cash[W.who] + s return true end
  vh.bank_take = function(s) W.pending[#W.pending + 1] = {who = W.who, sum = -s, at = W.now + 900} return true, "asked" end
  vh.bank_add = function(s) W.pending[#W.pending + 1] = {who = W.who, sum = s, at = W.now + 900} return true, "asked" end
  vh.note = function(o) W.notes[#W.notes + 1] = type(o) == "table" and tostring(o.title) .. ": " .. tostring(o.text) or tostring(o) if os.getenv("LAND_LOG") then print("  note", W.notes[#W.notes]) end return true end
  vh.notify = function(t) W.notes[#W.notes + 1] = t end
  vh.talk = function(o) assert(#(o.options or {}) <= 9, "nine answers at most") W.talk = o return 1 end
  vh.decide, vh.call = function(o) W.ask = o return 1 end, function(o) W.ask = o return 1 end
  vh.prompt = function(o) W.prompt = o return 1 end
  vh.phone_app = function(o) m.apps[o.id] = o return true end
  vh.phone_open = function() return true end
  vh.screen = function(o) m.screens[o.id] = o return o.id end
  vh.screen_open = function(k, path) W.screen = {m.screens[k], path} return true end
  vh.screen_close = function() W.screen = nil end
  vh.mission, vh.paused, vh.units = function() return W.mission == true end, function() return false end, function() return "metric" end
  vh.find_model, vh.joaat = hash, hash
  vh.model_key = function(e) if e == 1 then return W.who end return W.cars[e] and W.cars[e].key end
  vh.model_name = function() return "x" end
  vh.road_near = function(p) return {x = p.x, y = p.y, z = 5.0}, 90 end
  vh.street = function() return "Test St", nil, "Test Beach", "Test County" end
  vh.nearby_people, vh.goods = function() return {} end, function() return {} end
  vh.nearby_vehicles = function() local l = {} for e in pairs(W.cars) do l[#l + 1] = e end table.sort(l, function(a, b) return (W.cars[a].x - W.at.x) ^ 2 < (W.cars[b].x - W.at.x) ^ 2 end) return l end
  vh.spawn_vehicle = function(key, at) if not W.spawn then return nil end W.no = W.no + 1 W.cars[W.no] = {key = key, x = at.x, y = at.y, z = at.z, body = 1.0, engine = 1.0} W.last = W.no return W.no end
  vh.release = function(e) if W.sits ~= e then W.cars[e] = nil end return true end
  vh.delete = vh.release
  vh.vehicle_parts = function() return {}, true end
  vh.better = {running = function() return false end}
  setmetatable(vh, {__index = function(t, k) if NOT[k] == false then return nil end return function() return nil end end})
  m.vh = vh
  if W.dress then W.dress(vh) end
  local env = setmetatable({vh = vh}, {__index = _G})
  env.load = function(t, n, mode, e) return load(t, n, mode or "t", e or env) end
  W.mods[#W.mods + 1] = m
  assert(load(vh.read_file("main.lua"), "@" .. id .. "/main.lua", "t", env))()
  return m
end
local function mod(id) for _, m in ipairs(W.mods) do if m.id == id then return m end end end
local function step(ms)
  W.now = W.now + ms
  for i = #W.pending, 1, -1 do local p = W.pending[i] if W.now >= p.at then W.bank[p.who] = W.bank[p.who] + p.sum table.remove(W.pending, i) end end
  local q = W.queue
  W.queue = {}
  for _, e in ipairs(q) do for _, m in ipairs(W.mods) do for _, f in ipairs(m.on[e[1]] or {}) do f(e[1], copy(e[2], e[1])) end end end
  for _, m in ipairs(W.mods) do
    for i = 1, #m.timers do local t = m.timers[i] if t and not t.dead and W.now >= t.at then if t.ms then t.at = W.now + t.ms else t.dead = true end t.f() end end
    local left = {}
    for _, t in ipairs(m.timers) do if not t.dead then left[#left + 1] = t end end
    m.timers = left
  end
end
local function run(seconds) for _ = 1, math.ceil(seconds * 4) do step(250) end end
local PARTS = {"market", "car-dealer", "car-care"}
local function boot() W.mods = {} for _, id in ipairs(PARTS) do start(id) end emit("save_loaded", {matched = true, day = W.day}) run(3) end
local function save() return {stores = copy(W.stores, "save"), cash = {[11] = W.cash[11], [22] = W.cash[22]}, bank = {[11] = W.bank[11], [22] = W.bank[22]}, day = W.day, who = W.who} end
local function loadSave(s)                       -- the menu ends the mods and starts them again with the stores of that save
  for _, m in ipairs(W.mods) do for _, f in ipairs(m.stops) do f() end end
  W.stores, W.cash, W.bank, W.day, W.who = copy(s.stores, "save"), {[11] = s.cash[11], [22] = s.cash[22]}, {[11] = s.bank[11], [22] = s.bank[22]}, s.day, s.who
  W.pending, W.queue, W.cars, W.sits, W.talk, W.screen = {}, {}, {}, nil, nil, nil
  boot()
  emit("player_spawned", {}) run(2)
end
local function money(who) who = who or W.who local s = W.cash[who] + W.bank[who] for _, p in ipairs(W.pending) do if p.who == who then s = s + p.sum end end return s end
local function sent(name) return W.sent[name] or {} end
local function said(text) for _, t in ipairs(W.notes) do if t:find(text, 1, true) then return true end end return false end
local function page(path) local v = mod("car-dealer").apps.showroom.view v(path) run(1) return v(path) end
local function desk(path) local v = mod("car-dealer").screens.showroom.view v(path) run(1) return v(path) end
local function item(p, text) for _, i in ipairs(p) do if type(i) == "table" and i.text and i.text:find(text, 1, true) then return i end end end
local function garage() return W.stores.market.cars or {} end
local function byId(id) for _, c in ipairs(garage()) do if c.id == id then return c end end end
local function answer(id) local t = W.talk W.talk = nil assert(t, "nobody asks anything") for _, o in ipairs(t.options) do if o.id == id then assert(not o.why, id .. " is grey: " .. tostring(o.why)) t.on_answer(id) run(1) return end end error("no answer " .. id) end
local function hasAnswer(id) for _, o in ipairs(W.talk and W.talk.options or {}) do if o.id == id then return o end end end
local function days(n) for _ = 1, n do W.day = W.day + 1 run(3) end end
local HOUSE = {name = "Karin Dealership", kind = "dealer", what = "Car dealers", x = 0.0, y = 40.0, ground = 5.0, open = true}
local function places() emit("place_found", {["for"] = "car-dealer", list = {HOUSE}}) run(3) end
local function cheapest(house, kind)             -- the cheapest car of that house on the screen
  for _, i in ipairs(desk("h:" .. house)) do if i.open and (not kind or i.group == kind) then return i.open:sub(3), i end end
end

-- ------------------------------------------------------------------------------------------------ a whole purchase
W = world()
boot() places()
expect(item(page(""), "Karin Dealership") ~= nil and item(page("h:karin"), "") ~= nil, "the app knows the house and what stands there")
expect(W.prompt and W.prompt.text:find("Mei Tanaka"), "a key in front of the house, for nobody can be made here")
W.prompt.on_use() run(1)
expect(W.talk and W.talk.name == "Mei Tanaka" and W.talk.text:find("Coffee"), "she says hello the first time")
answer("advice") answer("3") answer("2")
expect(W.talk and W.talk.text:find("I would take the"), "advice ends with a car: " .. tostring(W.talk and W.talk.text))
local first = page("h:karin")
answer("show") run(3)
expect(next(W.cars) ~= nil and said("stands at the road"), "the car stands outside")
local testCar = W.last
W.at = {x = W.cars[testCar].x, y = W.cars[testCar].y, z = 5.0}
W.sits = testCar run(2)
for _ = 1, 6 do W.cars[testCar].x = W.cars[testCar].x + 100 run(1) end
for _ = 1, 6 do W.cars[testCar].x = W.cars[testCar].x - 100 run(1) end
W.sits = nil run(3)
expect(W.talk and W.talk.text:find("one piece"), "back from the test drive: " .. tostring(W.talk and W.talk.text))
expect(money() == 403000, "a test drive costs nothing")
local before = W.talk.options[#W.talk.options - 1].right
local ways = 0
while hasAnswer("less") and not hasAnswer("less").why and ways < 9 do answer("less") ways = ways + 1 end
expect(ways >= 2 and not hasAnswer("less"), "four words about the price, then no more")
answer("desk")
local id = W.screen and W.screen[2]:sub(3)
expect(id ~= nil, "the numbers are a screen")
local p = desk("c:" .. id)
expect(p.basket and p.basket.total > 0 and #p.basket.lines >= 1 and p.basket.why == nil, "the contract lies there: " .. tostring(p.basket and p.basket.why))
local price = p.basket.total
expect(item(p, "All at once").right == "chosen", "all at once unless you say so")
-- the first car is paid at once, and stays where it stands
local m0 = money()
expect(p.basket.pay() ~= false, "signed") run(0.5)
local again = mod("car-dealer").screens.showroom.view("c:" .. id)
expect(again.basket == nil or again.basket.why ~= nil, "not signed twice while the bank is busy")
run(4)
local one = garage()[1]
expect(#garage() == 1 and money() == m0 - price and one.paid == price, "paid once, one car: " .. #garage() .. ", " .. m0 - money() .. " of " .. price)
expect(#sent("car_bought") == 1 and sent("car_bought")[1].from == "car-dealer", "the police and the offices hear of it: " .. #sent("car_bought") .. tostring(sent("car_bought")[1].from))
expect(W.cars[testCar] ~= nil and mod("market") and one.at and math.abs(one.at.x - W.cars[testCar].x) < 1 and one.pick == nil, "the one outside is yours, right where it stands")
expect(#W.stores["car-dealer"].contracts == 1 and W.stores["car-dealer"].contracts[1].till == W.stores["car-dealer"].contracts[1].day + 20, "a contract with a warranty")
expect(desk("k:" .. one.ref).title == one.name, "it can be read")
emit("garage_buy", {id = one.ref, from = "car-dealer", car = {model = one.model, name = one.name}, price = price, sum = price}) run(4)
expect(#garage() == 1 and money() == m0 - price, "the same paper twice: still one car, paid once")

-- its life, as Car care tells it, comes off the price
emit("car_life", {key = tostring(hash(one.model)), km = 200, crashes = 2, services = 0}) run(1)

-- ------------------------------------------------------------------------------------------------ part exchange and ten instalments
mod("market").vh.emit("garage_ask", {classes = {"every", "suv"}}) run(2)
W.sits = nil
local id2, row2
for _, i in ipairs(desk("h:karin")) do if i.open and i.group == "new" and tonumber(i.price) > 30000 then id2, row2 = i.open:sub(3), i break end end
expect(id2 ~= nil, "a dearer one stands there")
local x = item(desk("x:" .. id2), one.name)
expect(x and x.price and x.price > 0, "they take the old one: " .. tostring(x and (x.why or x.right)))
expect(x and x.sub and x.sub:find("crash"), "and they see what it went through: " .. tostring(x and x.sub))
x.on(0)
item(desk("c:" .. id2), "10 instalments").on(0)
p = desk("c:" .. id2)
expect(item(p, "10 instalments").right == "chosen" and #p.basket.lines >= 3, "old car and instalments stand in the contract")
expect(item(p, "Lease, 10 days").why == "A lease goes without a part exchange", "no lease with a part exchange")
-- a load between the pen and the booking: neither the money nor a car is lost or there twice
local s = save()
local m1 = money()
p.basket.pay() step(250) step(250)
local mid = save()                               -- the game saves just now: asked for, and not booked
run(5)
expect(#garage() == 1 and garage()[1].name ~= one.name and money() == m1 - p.basket.total, "the new one is there, the old one gone, in one go")
loadSave(s) run(40)
expect(#garage() == 1 and garage()[1].name == one.name and not garage()[1].held and money() == m1, "an older save: the old car and the money are back")
loadSave(mid) run(60)
expect(#garage() == 1 and money() == m1 and garage()[1].name == one.name and not garage()[1].held, "a save from the middle of it, the bank never booked: the old car is yours, nothing is paid (" .. #garage() .. " cars, " .. m1 - money() .. ")")
-- and now for good
p = desk("c:" .. id2)
expect(p.basket and p.basket.why == nil, "it can be signed again: " .. tostring(p.basket and p.basket.why))
if not item(p, "10 instalments") or item(p, "10 instalments").right ~= "chosen" then item(desk("x:" .. id2), one.name).on(0) item(desk("c:" .. id2), "10 instalments").on(0) p = desk("c:" .. id2) end
local down = p.basket.total
p.basket.pay() run(5)
local two = garage()[1]
expect(#garage() == 1 and two.loan and two.loan.n == 10 and money() == m1 - down, "ten instalments to go")
local each, m2 = two.loan.each, money()
days(1) expect(garage()[1].loan.n == 9 and money() == m2 - each, "one a day: " .. garage()[1].loan.n .. ", " .. m2 - money())
-- the other character has a purse of their own
local lucia = money(22)
W.who = 22 run(3) days(2)
expect(money(22) == lucia and garage()[1].loan.n == 9, "nobody else pays them")
expect(#sent("contacts") > 0 and W.stores["car-dealer"]["who_16"].mem.karin.bought == 0, "nobody remembers a customer they have not seen")
W.who = 11 run(4)
expect(garage()[1].loan.n == 8 and money() == m2 - 2 * each, "back again: the instalment of today")
local half = save()
days(8)
expect(garage()[1].loan == nil and money() == m2 - 10 * each, "the last one is paid: " .. tostring(garage()[1].loan and garage()[1].loan.n) .. ", " .. m2 - money() .. " of " .. 10 * each)
days(3) expect(money() == m2 - 10 * each, "and nothing after it")
loadSave(half) expect(garage()[1].loan.n == 8 and money() == m2 - 2 * each, "a load goes back to eight")
days(8) expect(garage()[1].loan == nil and money() == m2 - 10 * each, "and it is paid off once more, not twice")

-- ------------------------------------------------------------------------------------------------ a lease, and giving it back
local id3
for _, i in ipairs(desk("h:karin")) do if i.open and i.group == "new" then id3 = i.open:sub(3) break end end
item(desk("c:" .. id3), "Lease, 10 days").on(0)
p = desk("c:" .. id3)
local m3 = money()
p.basket.pay() run(5)
local leased = garage()[2]
expect(leased and leased.lease and leased.loan.n == 10 and money() == m3 - p.basket.total, "leased")
local shop = mod("market").apps.forecourt
expect(item(shop.view("m:" .. leased.id), "To a dealer") == nil, "nobody sells what is not theirs")
days(10)
leased = byId(leased.id)
expect(leased.loan == nil and leased.lease.over ~= nil and #sent("garage_lease_over") == 1, "over after ten days")
local m4 = money()
item(shop.view("m:" .. leased.id), "Give it back").on(0) run(3)
expect(byId(leased.id) == nil and money() == m4, "given back in good order, for nothing")
expect(#W.stores["car-dealer"].contracts == 2, "and that contract is over")

-- ------------------------------------------------------------------------------------------------ Rudy
W.stores["car-dealer"]["who_B"].rudy = nil
days(2)
local rudy = page("h:rudy")
expect(item(page(""), "Rudy's back yard") ~= nil and #rudy >= 3, "Rudy wrote, and has cars")
local bad
for _ = 1, 8 do
  for _, i in ipairs(page("h:rudy")) do
    if type(i) == "table" and i.open and not bad then
      page(i.open)
      local d
      local v = item(page(i.open), "Have it brought outside")
      if v then bad = i.open:sub(3) end
    end
  end
end
page("c:" .. bad) item(page("c:" .. bad), "I want it in writing").on(0)
W.bank[11] = 300000 W.cash[11] = 4000 run(2)
local c = page("c:" .. bad)
expect(item(c, "10 instalments").why == "He takes cash and nothing else", "no bank in his yard")
local n = #garage()
item(c, "Sign,").on(0) run(5)
local r = garage()[#garage()]
expect(#garage() == n + 1 and r.ref ~= nil, "bought from Rudy")
if r.hidden then
  local names = item(shop.view("m:" .. r.id), "D")
  local hid = next(r.hidden)
  emit("garage_do", {car = r.id, act = "found", fault = hid}) run(3)
  local k = page("k:" .. r.ref)
  expect(item(k, "Ring Rudy") ~= nil and #sent("garage_found") == 1, "what he did not say comes out")
  item(k, "Ring Rudy").on(0) item(page("k:" .. r.ref), "small claims").on(0) run(1)
  local cl = sent("claim")[#sent("claim")]
  expect(cl and cl.mine == true and cl.proof == 2 and cl.who == "Rudy Vance", "and paper counts at the court")
  expect(item(page("k:" .. r.ref), "small claims").why ~= nil, "once")
else print("note: that one had nothing to hide") end

-- ------------------------------------------------------------------------------------------------ forty days, with loads and both characters
local worst, count = 0, #garage()
local base = money()
local books, taken = {}, 0
for d = 1, 40 do
  W.hour = 9 + d % 10
  days(1)
  if d % 9 == 0 then W.who = W.who == 11 and 22 or 11 run(2) end
  if d % 13 == 0 then local k = save() days(1) loadSave(k) end
  for _, path in ipairs({"", "h:karin", "h:rudy", "h:westview", "k:" .. two.ref}) do local pg = page(path) assert(#pg >= 0 and #pg <= 80, "a page of the phone holds 80 lines") end
  local seen = {}
  for _, car in ipairs(garage()) do expect(not seen[car.ref or car.id], "no car twice, day " .. d) seen[car.ref or car.id] = true end
end
expect(#garage() == count, "forty days: no car lost, none more (" .. count .. ", " .. #garage() .. ")")
expect(W.cash[11] >= 0 and W.bank[11] >= 0 and W.cash[22] >= 0, "nobody is below nothing")
local letters = 0
for _, l in ipairs(sent("mail")) do if l.from == "car-dealer" then letters = letters + 1 end end
expect(letters < 60, "and not a letter every day: " .. letters)
-- without Market nothing is sold, and it says why
W = world() W.mods = {} start("car-dealer") run(3) places()
expect(item(page(""), "Market apps") ~= nil and #sent("garage_buy") == 0, "alone it says what it needs")
W.prompt.on_use() run(1)
expect(hasAnswer("stock").why ~= nil and hasAnswer("hint") ~= nil, "they still talk")

-- ------------------------------------------------------------------------------------------------ outdoors: the course, and forty days in the woods
-- A deer whenever the season is open, now and then a panther, a kill nobody can be sure of, loads in between, and the other character who
-- never hunts and hears of nothing.
W = world() W.who, W.hour = 11, 8
local ZERO = 719468                              -- the day stage.lua gives to 1970-01-01
W.day = 28 * 26440 + 1 - ZERO                    -- the second day of a season for deer, in a real calendar
local function civil(what) return function() local t = os.date("!*t", W.day * 86400) return what == "month" and t.month - 1 or t[what] end end
NATIVE["CLOCK::GET_CLOCK_YEAR"], NATIVE["CLOCK::GET_CLOCK_MONTH"], NATIVE["CLOCK::GET_CLOCK_DAY_OF_MONTH"] = civil("year"), civil("month"), civil("day")
PARTS = {"outdoors"}
W.stores.outdoors = {cfg = {hunt = true}}
do
  local beast, dead, source, fires, no, target = {}, {}, {}, false, 5000, nil
  local there, coords = NATIVE["ENTITY::DOES_ENTITY_EXIST"], NATIVE["ENTITY::GET_ENTITY_COORDS"]
  NATIVE["PED::IS_PED_HUMAN"] = function(e) return beast[e] == nil end
  NATIVE["PED::IS_PED_SHOOTING"] = function() return fires end
  NATIVE["PED::GET_PED_SOURCE_OF_DEATH"] = function(e) return source[e] end
  NATIVE["ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY"] = function(e) return e == target and W.hits == true end
  NATIVE["ENTITY::DOES_ENTITY_EXIST"] = function(e) return beast[e] ~= nil or there(e) end
  NATIVE["ENTITY::IS_ENTITY_DEAD"] = function(e) return dead[e] == true end
  NATIVE["ENTITY::GET_ENTITY_COORDS"] = function(e) return beast[e] and {x = 50.0, y = 0.0, z = 5.0} or coords(e) end
  W.dress = function(vh)
    vh.road_near = function(p) return {x = p.x + 300, y = p.y, z = 5.0}, 0 end
    vh.nearby_people = function() local l = {} for e in pairs(beast) do if not dead[e] then l[#l + 1] = e end end return l end
    vh.model_name = function(k) return beast[k] or "x" end
    vh.model_key = function(e) if e == 1 then return W.who end return beast[e] and e end
    vh.weapon = function() return 0x1234567 end
    vh.aimed_entity = function() return target end
  end
  local function my(who) return W.stores.outdoors["hunt_" .. string.format("%X", who or W.who)] or {} end
  local function app(path) return mod("outdoors").apps.trails.view(path) end
  local function shoot(kind, sure)               -- answers the key at the place, or nil
    no = no + 1
    target = no
    beast[no] = kind run(4)
    fires = true run(0.5) fires = false
    dead[no] = true if sure then source[no] = 1 end
    W.prompt = nil run(3)
    beast[no] = nil
    return W.prompt
  end
  boot()
  -- the course: six questions, the right one each time, and three calm shots, for nothing can be put up here
  item(app("h"), "Take the hunting course").on(0) run(1)
  local n = 0
  while W.talk and n < 9 do n = n + 1 answer("1") end
  expect(n == 6 and my().theory == true and W.cash[11] == 3000 - 45, "six questions, paid once: " .. n)
  local s0 = save() loadSave(s0)
  item(app("h"), "The field").on(0) run(1)
  for _ = 1, 3 do fires = true run(0.25) fires = false run(1) end
  expect(my().course == W.day + ZERO and #sent("course_done") == 1 and sent("course_done")[1].id == "hunting" and W.cash[11] == 3000 - 45, "the course is passed, and a load in between costs nothing")
  -- a deer: the key, the meat, the head
  local function fair() local pr = shoot("crm_deer_whitetailed_m_00", true) if pr then pr.on_use() run(6) end return pr end
  expect(fair() ~= nil and my().meat.deer == 5 and #my().heads == 1 and #my().sins == 0, "a deer in season")
  local taken, deer, fined, asked = 1, 1, 0, 0
  for d = 1, 40 do
    W.day = W.day + 1 run(3)
    local open = ((W.day + ZERO) % 28) + 1 <= 16
    if d % 3 == 0 and open then
      expect(fair() ~= nil, "day " .. d .. ": a deer") taken, deer = taken + 1, deer + 1
      expect(#my().sins == 0, "nothing wrong with it, day " .. d)
    elseif d % 7 == 0 then                       -- a panther, rung in at once
      local cash = W.cash[11]
      W.cash[11] = 3000
      shoot("crm_panther_florida_m_00", true).on_use() run(1) answer("report")
      expect(#my().sins == 0 and W.cash[11] == 2700, "half the fine, and it is over: " .. 3000 - W.cash[11]) W.cash[11] = cash fined = fined + 1 taken = taken + 1
    elseif d % 5 == 0 then
      local before = #my().taken
      expect(shoot("crm_panther_florida_m_00", false) == nil, "nobody knows who did it: nothing to answer for, day " .. d) asked = asked + 1
      run(1) expect(#my().taken == before and #my().sins == 0, "and nothing is written down")
    end
    if d % 11 == 0 then                          -- an older save: what was shot after it has not been
      local k, c = save(), #my().taken
      W.day = W.day + 1 run(2) shoot("crm_rabbit_marsh_m_00", true) run(1)
      loadSave(k) expect(#my().taken == c and W.day == k.day, "a load takes it back, day " .. d)
    end
    if d % 9 == 0 then W.who = 22 run(3) expect(#(my().taken or {}) == 0 and my().course == nil, "the other one has shot nothing") W.who = 11 run(3) end
    for _, path in ipairs({"", "h", "s", "b", "f", "p"}) do local pg = app(path) assert(#pg > 0 and #pg <= 80, path) end
  end
  expect(#my().taken == math.min(60, taken) and #my().heads == math.min(12, deer) and my().meat.deer == math.min(20, deer * 5), string.format("forty days: %d in the book of %d, %d heads", #my().taken, taken, #my().heads))
  expect(#sent("offence") == 0 and #sent("licence_set") == 0 and fined > 0 and asked > 0, "never in the record: " .. #sent("offence"))
  mod("outdoors").vh.emit("hunt_ask", {}) run(1)
  local h = sent("hunt")[#sent("hunt")] expect(h.licence == "valid" and #h.season > 8, "the contract: licence and seasons")
end
-- ------------------------------------------------------------------------------------------------ cars stand where you left them
W = world()
W.spawn = true
PARTS = {"market"}
local function cars() return W.stores.market.cars or {} end
local function of(id) for _, c in ipairs(cars()) do if c.id == id then return c end end end
local function made(id)                          -- the entity that stands within 60 m of the place in the papers, of that model
  local c = of(id)
  local at = c.at or c.pick
  for e, v in pairs(W.cars) do if v.key == hash(c.model) and at and at.x and math.abs(v.x - at.x) < 1 and math.abs(v.y - at.y) < 1 then return e end end
end
local function goTo(x, y) W.at = {x = x, y = y or 0.0, z = 5.0} run(8) end
local function known() emit("place_found", {["for"] = "market", list = {{name = "Karin Dealership", kind = "dealer", what = "dealer", x = 3000.0, y = 0.0, ground = 5.0}}})
  emit("place_found", {["for"] = "market", list = {{name = "Lowballers Customs", kind = "repair", what = "repair", x = 6000.0, y = 0.0, ground = 5.0}}})
  emit("place_found", {["for"] = "market", list = {{name = "Ocean Beach Parking", kind = "parking", what = "parking", x = 7000.0, y = 0.0, ground = 5.0}}})
  emit("place_found", {["for"] = "market", list = {{name = "Police Station", kind = "police", what = "police", x = 8000.0, y = 0.0, ground = 5.0}}}) run(3) end
local function drive(id, x, y)                   -- sit in it, go there, get out
  local e = made(id)
  assert(e, "no car " .. id .. " to sit in")
  W.at = {x = W.cars[e].x, y = W.cars[e].y, z = 5.0} W.sits = e run(2)
  for k = 1, 4 do W.cars[e].x, W.cars[e].y = W.cars[e].x + (x - W.cars[e].x) * k / 4, W.cars[e].y + (y - W.cars[e].y) * k / 4 W.at = {x = W.cars[e].x, y = W.cars[e].y, z = 5.0} run(1) end
  W.sits = nil run(2)
  return e
end
-- a store from before: one with a last place, one without, one that was called to a waypoint
W.stores.market = {cars = {{id = 1, model = "sultan", name = "Sultan", state = 64, miles = 120, paid = 20000, day = 1, at = {x = 500.0, y = 0.0, z = 5.0, h = 0.5}, parts = {4, 9}, due = false}, {id = 2, model = "bison", name = "Bison", state = 100, miles = 5, paid = 15000, day = 1, due = false},
  {id = 3, model = "comet2", name = "Comet", state = 90, miles = 9, paid = 60000, day = 1, at = {x = 520.0, y = 0.0, z = 5.0, h = 0}, due = true, hand = true}}, no = 3, day = 1, cfg = {theft = false}}      -- no check depends on chance
boot() known() run(8)
expect(#cars() == 3 and of(1).at.x == 500 and of(1).due == nil and of(3).hand == nil, "an older store: nothing is lost")
expect(of(2).pick and of(2).pick.name == "Karin Dealership" and of(2).at == nil, "one without a place waits at a dealer's: " .. tostring(of(2).pick and of(2).pick.name))
local letters = 0 for _, m in ipairs(sent("mail")) do if m.subject == "Your cars stand where you leave them" then letters = letters + 1 end end
expect(letters == 1 and money() == 403000, "one short word about it, and nothing is paid: " .. letters)
goTo(400) expect(made(1) and made(3) and not made(2), "the two in one street stand there both")
expect(math.abs(W.cars[made(1)].body - 0.64) < 0.02, "in the state it was left")
goTo(2900) local pickup = made(2) or nil for e, v in pairs(W.cars) do if v.key == hash("bison") then pickup = e end end
expect(pickup ~= nil and made(1) == nil, "the third one waits at the dealer's, the others are far away")
W.at = {x = W.cars[pickup].x, y = W.cars[pickup].y, z = 5.0} W.sits = pickup run(2) W.cars[pickup].x, W.cars[pickup].y = 3400.0, 30.0 run(2) W.cars[pickup].body = 0.8 run(2) W.at = {x = 3400.0, y = 30.0, z = 5.0} W.sits = nil run(3)
expect(of(2).pick == nil and of(2).at.x == 3400 and math.abs(of(2).state - 80) < 1, "fetched, parked, with a dent: " .. tostring(of(2).state))
goTo(420) drive(1, 540.0, 0.0) local e1 = made(1) W.cars[e1].h = 1.2 W.sits = e1 run(2) W.sits = nil run(3)
expect(of(1).at.x == 540 and math.abs(of(1).at.h - 1.2) < 0.01, "parked a little further on, turned")
goTo(20000) expect(next(W.cars) == nil, "far away none of them is in the world")
local kept = copy(cars(), "cars")
local s12 = save()
local function same(what) for i, k in ipairs(kept) do local c = of(k.id) expect(c and c.at.x == k.at.x and c.at.y == k.at.y and c.at.h == k.at.h and c.state == k.state and #(c.parts or {}) == #(k.parts or {}), what .. ": " .. k.name) end expect(#cars() == #kept, what .. ": as many as before") end
loadSave(s12) known() same("after a load")
W.who = 22 days(3) same("three days later as the other character")
goTo(430) expect(made(1) and made(3) and W.cars[made(1)].x == 540 and W.cars[made(3)].x == 520, "the other one finds both in the street")
goTo(3300) expect(made(2) and math.abs(W.cars[made(2)].body - 0.8) < 0.02, "and the third with its dent")
W.who = 11 goTo(20000) same("and you as well")
-- a load while you stand beside them, and one while a mission runs
goTo(430) local s13 = save() loadSave(s13) known() run(8) expect(made(1) and made(3), "a load beside them: they stand there again") same("a load beside them")
W.mission = true goTo(3300) expect(made(2) == nil and made(1) ~= nil, "in a mission nothing is made and nothing taken away")
W.mission = false run(8) expect(made(2) ~= nil and made(1) == nil, "after it all is as ever")
-- somebody stands in the place
goTo(20000) W.cars[1] = nil W.cars[50] = {key = 5, x = 540.0, y = 0.5, z = 5.0, body = 1.0, engine = 1.0} W.at = {x = 440.0, y = 0.0, z = 5.0} run(6)
expect(made(1) == nil and made(3) ~= nil, "somebody stands in the place: it waits") run(30)
expect(made(1) ~= nil and math.abs(of(1).at.x - 540) + math.abs(of(1).at.y) > 5 and math.abs(of(1).at.x - 540) < 60 and said("Somebody took the place"), "then as near as there is room, and you hear of it")
W.cars[50] = nil
-- from the app: it waits at the dealer's, for days
local n0, m12 = #cars(), money()
local buy = item(mod("market").apps.forecourt.view("n:blista2"), "Buy for") buy.on(0) run(6)
local new = cars()[#cars()]
expect(#cars() == n0 + 1 and money() == m12 - new.paid and new.pick.name == "Karin Dealership" and new.at == nil, "from the app: at the dealer's")
goTo(3000) expect(made(new.id) == nil and new.at == nil, "not before it is ready") days(2) run(185) goTo(2900) new = of(new.id)
expect(new.at ~= nil and new.pick ~= nil and said("is ready"), "then it stands there")
loadSave(save()) known() goTo(2900) expect(made(new.id) ~= nil and of(new.id).pick ~= nil, "after a load as well") drive(new.id, 3420.0, 30.0) expect(of(new.id).pick == nil and of(new.id).at.x == 3420, "you drive it away")
-- a theft, with loads in between
W.day = W.day + 1 goTo(20000)
for _, c in ipairs(cars()) do if c.id == 1 then c.stolen = {day = W.day, live = 0} end end
loadSave(save()) known()
goTo(of(1).at.x - 60) expect(made(1) == nil and not of(1).stolen.seen, "the place is empty, and you do not see it yet")
goTo(of(1).at.x - 10) expect(of(1).stolen.seen == true and said("is gone. You left it right here"), "you find it empty")
item(mod("market").apps.forecourt.view("m:1"), "Report it stolen").on(0) run(1)
local how, over, was12, state12 = of(1).stolen.found, of(1).stolen.over, money(), of(1).state
local s14 = save()
local gap = over - of(1).stolen.told
local function theEnd() days(gap) run(30) end
theEnd()
if how then expect(of(1) and of(1).stolen == nil and of(1).pick.name == "Police Station" and of(1).state < state12 and money() == was12, "the police have it")
else expect(of(1) == nil and money() > was12, "the insurance pays") end
local after = money() loadSave(s14) known() expect(of(1).stolen.found == how, "a load does not roll again") theEnd() expect(money() == after, "and it is paid once: " .. money() - after)
-- the recovery
goTo(3300) local e2 = made(2) W.sits = e2 run(2) W.cars[e2].wet = 0.9 run(1) W.sits = nil run(3)
expect(of(2).sunk == true, "left in the water") local fee0 = money()
item(mod("market").apps.forecourt.view("m:2"), "Have it recovered").on(0) run(4)
expect(of(2).sunk == nil and of(2).pick.name == "Lowballers Customs" and money() < fee0 and money() > fee0 - 1000, "brought to a workshop for a fee: " .. fee0 - money()) run(185)
goTo(5900) expect(made(2) ~= nil, "there it stands")
-- forty days, a load now and then: every car is still somewhere
for d = 1, 40 do
  days(1)
  if d % 5 == 0 then goTo(d % 2 == 0 and 430 or 3300) end
  if d % 11 == 0 then loadSave(save()) known() end
  local live = 0 for _ in pairs(W.cars) do live = live + 1 end
  assert(live <= 3, "three of yours at the most: " .. live)
end
for _, c in ipairs(cars()) do expect(c.at or c.pick, c.name .. " is somewhere after forty days") end
expect(#W.queue < 60, "no flood of events")

print(string.format("land_test: %s (%d ok, %d failed)", failed == 0 and "PASS" or "FAIL", passed, failed))
os.exit(failed == 0 and 0 or 1)
