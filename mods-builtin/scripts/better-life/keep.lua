-- Everything the mods sell, one entry each. tests/keeptest.cpp takes every one of them through a whole life: bought, saved, a death, an arrest,
-- the other character, off and on, a new start, an earlier save, sold. A new thing to buy is one more entry here and nothing else.
--   id, mod, part      its name in the results; the folder of the mod, and the part of Better Life
--   with               further mods and parts that have to be on
--   set(T)             before every step: what the test answers in the game's place (T.fake ends with the step)
--   ready(T)           once, before the first save: what has to be there before one can buy
--   price(T)           what the mod shows, in dollars. Read it off the row when there is one
--   buy(T), sell(T)    one press of the key. Both are pressed twice, the money may move once
--   has(T)             what you have: a number, or a short text. many = true: each press buys one more, and each is paid
--   worth(T)           what the sale shows
--   works(T)           true when the thing does what it is for
--   denied(T)          takes the permit away; then nothing may be sold to you
--   undo(T)            gives back what cannot be sold, for the round in the game
--   MEMO               what an earlier step left with note(key, value), as text
-- What else an entry says in numbers and words: wallet, bank, hour (at the beginning); poor (dollars left in the wallet when there is no
-- money, 0); death, arrest, off: "kept" (left out), "lost", "skip" or the text of has() after it; death_costs, arrest_costs, off_pays; other = "own": each of
-- the two characters has their own, or the text of has() for the other one; service = true: paid and used up, so only the price, the refusal and an earlier save are tried; every(T): all the articles of a counter as a list of
-- {name, price, buy, sum}: each one is bought once and has to cost its price (sum below nothing: it brings that much); gives = true: money comes with it, and the
-- price is below nothing; left: has() after the sale; store: settings the mods begin with, as they lie in the store; free = true: it cost no money of yours; turns = true: it becomes the same sum of money by itself; fault: the words of a complaint
-- that is known and written down. It has to be there still, or the test says that it can go.
local LIST, THING, STEP, MEMO = LIST, THING, STEP, MEMO
local THINGS = {}
local billed, deal                                 -- what an entry has made for its own test: a bill, a car to be looked at
local function add(t) THINGS[#THINGS + 1] = t return t end
-- Shops and offices are open at noon. By day the clock stays the real one: Economy counts each jump of it, and a day went by in a run of 2026-12-25.
local function noon() local h = vh.native("CLOCK::GET_CLOCK_HOURS") if type(h) ~= "number" or h < 9 or h > 18 then T.fake("CLOCK::GET_CLOCK_HOURS", 12) end end
local function put(key, value) T.log("keep", key .. "=" .. tostring(value)) end
local function note(key, value) put("memo." .. key, value) MEMO[key] = tostring(value) end
-- The first amount in a text: "Buy: Tent, $1,200" -> 1200
local function dollars(text) local n = tostring(text or ""):match("%$%s*([%d,]+)") return n and math.tointeger(tonumber((n:gsub(",", "")))) end
local function rowPrice(row) local r = T.row(row) return r and dollars(r.label) end
local function money() return (vh.cash() or 0) + (vh.bank() or 0) end
local function calm(ms)                           -- until nothing is booked any more
  local last, since, stop = money(), vh.ticks(), vh.ticks() + (ms or 40000)
  while vh.ticks() < stop and vh.ticks() - since < 5500 do
    vh.wait(100)
    if money() ~= last then last, since = money(), vh.ticks() end
  end
end
-- A switch or slider of its page, for good: as the player sets it. A slider goes by the number of the step
local function setRow(label, v)
  local r = T.row(label)
  if not r then error("no row \"" .. label .. "\"", 2) end
  if r.kind == "slider" then v = r.low + (v - 1) * r.step end
  r.fn(v)
  vh.wait(150)
end
local function count(list) local n = 0 for _ in pairs(list or {}) do n = n + 1 end return n end
-- A button or row of a page of the phone or a screen that begins with TEXT
local function item(page, text) for _, i in ipairs(page or {}) do if type(i) == "table" and i.text and tostring(i.text):sub(1, #text) == text then return i end end end
local function phone(app, path, text) local i = item((T.phone(app, path)), text) if not i then error("no \"" .. text .. "\" in " .. app .. " /" .. path, 2) end return i end
local function click(i) if i.why or i.lock then error("\"" .. tostring(i.text) .. "\" is grey: " .. tostring(i.why or i.lock), 2) end i.on() end

-- ---------------------------------------------------------------- the stall of the test itself
add{id = "stall:car", mod = "stall", sells = true, price = function() return rowPrice("Buy a car") end, buy = function() T.press("Buy a car") end,
  worth = function() return rowPrice("Sell the car") end, sell = function() T.press("Sell the car") end, has = function() return T.need("cars") end}

-- ---------------------------------------------------------------- Outdoors
for i, name in ipairs({"A bedroll and a pan", "Small tent and chair", "The whole camp"}) do
  add{id = "outdoors:gear" .. i, mod = "better-life", part = "outdoors", price = function() return rowPrice("Buy: " .. T.need("GEAR")[i].name) end,
    buy = function() T.press("Buy: " .. T.need("GEAR")[i].name) end, has = function() local my = T.need("my") return (my.gear or 0) .. ", " .. (my.gear and my.wear or 0) end}
end
add{id = "outdoors:mend", mod = "better-life", part = "outdoors", ready = function() local my = T.need("my") my.gear, my.wear = 2, 40 T.need("save")() T.need("build")() end,
  price = function() return math.max(5, math.ceil(T.need("GEAR")[2].price * 60 / 250)) end, buy = function() T.press("Mend the gear") end, has = function() return T.need("my").wear end}
add{id = "outdoors:provisions", mod = "better-life", part = "outdoors", many = true, price = function() return rowPrice("Provisions for three meals") end,
  buy = function() T.press("Provisions for three meals") end, has = function() return T.need("my").food // 3 end}

-- ---------------------------------------------------------------- Small businesses
local function quietShops() for _, r in ipairs({"Something happens each day", "People in the shop", "Staff and customers with troubles", "Rivals and protection money"}) do setRow(r, false) end setRow("Robberies, chance a day", 1) end
local function shops() return T.need("shops") end
local function onFoot() T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = 20000.0, y = 20000.0, z = 5.0} end) end
local function firstShop(kind) return function() quietShops() T.choose("Kind", kind or 1) T.press("Open it where I stand") vh.wait(500) if #shops() ~= 1 then error("no shop") end end end
for i, k in ipairs({"stand", "kiosk", "wash", "bar", "club"}) do
  add{id = "business:" .. k, mod = "better-life", part = "business", set = onFoot, ready = quietShops, sells = true, wallet = 20000,
    price = function() T.choose("Kind", i) return dollars(T.row("Kind").options[i]) end, buy = function() T.choose("Kind", i) T.press("Open it where I stand") end,
    has = function() local s = shops()[1] return #shops() .. (s and " " .. s.name or "") end,
    -- all it is worth: what a wallet does not take at once goes into the account (the setting "A sale pays all a shop is worth", on). The
    -- first press of "Sell it" asks and names the sum, the second within ten seconds sells: the two presses of the test are one sale
    worth = function() return T.need("worth")(shops()[1]) + shops()[1].till end, sell = function() T.press("Sell it") end}
end
add{id = "business:goods", mod = "better-life", part = "business", set = onFoot, ready = firstShop(2),
  price = function() local s = shops()[1] return math.max(1, math.floor(T.need("goods")(s) * (1 - s.stock))) end, buy = function() T.press("Order goods") end,
  has = function() local s = shops()[1] return (s.order or s.stock > 0.9) and 1 or 0 end}
add{id = "business:manager", mod = "better-life", part = "business", set = onFoot, ready = firstShop(2), price = function() return rowPrice("Hire a manager") end,
  buy = function() T.press("Hire a manager") end, has = function() return shops()[1].manager and 1 or 0 end}
add{id = "business:camera", mod = "better-life", part = "business", set = onFoot, ready = firstShop(2), price = function() return rowPrice("Put up a camera") end,
  buy = function() T.press("Put up a camera") end, has = function() return shops()[1].camera and 1 or 0 end}
add{id = "business:larger", mod = "better-life", part = "business", set = onFoot, ready = firstShop(1), many = true, price = function() return dollars(T.says("To make it bigger")) end,
  buy = function() if (shops()[1].level or 0) < 1 then T.press("Make it bigger") end end, has = function() return shops()[1].level or 0 end}

-- ---------------------------------------------------------------- Backroom: what is paid for before it is there
local function dark()
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = 0}, 90 end)
  T.fakeVh("spawn_object", function() return nil end)
  T.till(4000, function() return T.get("my") ~= nil end)
end
local function honest() for _, r in ipairs({"Sellers can cheat", "Police traps", "Meetings in person"}) do setRow(r, false) end end
local function offer(id) for _, o in ipairs(T.need("my").offers) do if o.id == id then return o end end error("no offer " .. id) end
add{id = "backroom:pistol", mod = "better-life", part = "backroom", set = dark, ready = honest, other = "own", service = true, price = function() return offer("pistol").price end,
  buy = function() T.need("buy")(offer("pistol")) end}
add{id = "backroom:debt", mod = "better-life", part = "backroom", set = dark, other = "nothing",
  ready = function() honest() T.need("my").credit = {sum = 517, seller = 1, id = "pistol", due = T.need("minute")() + 1440, late = 0} T.need("save")() end,
  price = function() return 517 end, buy = function() T.press("Pay your debt") end, has = function() return T.need("my").credit and "owes" or "nothing" end, off = "skip"}

-- ---------------------------------------------------------------- Car trade
local function trader() T.need("mine")() end
local function readyCar() trader() local my = T.need("my")
  my.cars[1] = {id = "k1", model = "stanier", state = 0.8, faults = {}, known = {}, paid = 8000, spent = 0, due = T.need("S").day() + 3} T.need("save")() end
for i = 1, 2 do
  add{id = "car-trade:car" .. i, mod = "better-life", part = "car-trade", set = trader, other = "own", sells = true, wallet = i == 1 and 20000 or 0,      -- out of the wallet, and out of the account
    price = function() local a = T.need("my").ads[i] a.price = math.min(a.price, 19000) return a.price end, buy = function() T.need("H", "=yard").buy(T.need("my").ads[i]) end, has = function() return #T.need("my").cars end,
    worth = function() return T.need("dealerPrice")(T.need("my").cars[1]) end, sell = function() T.press("Let a dealer take it") end}
end
add{id = "car-trade:expert", mod = "better-life", part = "car-trade", set = trader, ready = readyCar, other = "own", price = function() return 150 end, buy = function() T.press("Have an expert look at it") end,
  has = function() local c = T.need("my").cars[1] return c and (c.looked and 1 or 0) or 0 end}
add{id = "car-trade:repair", mod = "better-life", part = "car-trade", set = trader, ready = readyCar, other = "own", price = function() return dollars(T.says("To put it right")) end,
  buy = function() T.press("Put it right") end, has = function() local c = T.need("my").cars[1] return c and c.spent or 0 end}

-- ---------------------------------------------------------------- Casino night: chips are money that lies at the desk
add{id = "casino:chips", mod = "better-life", part = "casino", other = "own", set = function() T.set("toldAt", vh.ticks() + 1e9) end,      -- else they are paid out by themselves after a minute
  price = function() return 200 end, buy = function() if T.need("my").chips == 0 then T.need("buy")(200) end end,
  has = function() T.need("fetch")() return T.need("my").chips end, sells = true, worth = function() return T.need("my").chips end, sell = function() T.press("Collect your chips") end,
  turns = true}                                   -- chips nobody plays with are paid out in full by themselves: thing and money together stay the same

-- ---------------------------------------------------------------- City services
add{id = "city:daypass", mod = "better-life", part = "city-services", price = function() return rowPrice("Buy a day pass") end, buy = function() T.press("Buy a day pass") end,
  has = function() return T.says("Day pass") end}
local function atDesk(id, act) return function() T.emit("office_do", {from = "city-services", id = id, act = act, clerk = "Test"}) vh.wait(100) end end
local function cityCase(id) T.mark() T.emit("office_ask", {}) vh.wait(200) for _, e in ipairs({T.sent("office_case")}) do end end
local function permits() return T.need("town").my() end
add{id = "city:weekpass", mod = "better-life", part = "city-services", ready = atDesk("address", "flat"), price = function() return T.need("WEEK", "=townhall") end, buy = atDesk("week", "buy"),
  has = function() return T.says("Day pass") end, other = "own", denied = function() permits().address = nil end, permit = true}
add{id = "city:camping", mod = "better-life", part = "city-services", price = function() return T.need("CAMP", "=townhall") end, buy = atDesk("camp", "buy"), other = "own", has = function() return permits().camp or 0 end}

-- ---------------------------------------------------------------- the firms of the jobs, and who works there
for _, j in ipairs({{"taxi", "fares", 5000, "set"}, {"courier", "done", 4000}}) do
  local function rank() vh.store.set(j[2], 60) T.set(j[2], 60) end
  local function may() if j[1] == "courier" then T.fakeVh("nearby_people", function() return {} end) end T.set(j[2], 60) end
  add{id = j[1] .. ":firm", mod = j[1], set = may, ready = rank, price = function() return dollars(T.says("What it costs")) end, buy = function() T.press("Open the firm") end,
    has = function() return T.need("firm").my.open and 1 or 0 end}
  add{id = j[1] .. ":driver", mod = j[1], set = may, ready = function() rank() T.press("Open the firm") end, many = true, price = function() return dollars(T.says("What it costs")) end,
    buy = function() T.press("Hire a driver") end, has = function() return T.need("firm").my.drivers end}
end

-- ---------------------------------------------------------------- My plane
local function field(id) for _, f in ipairs(T.need("FIELDS")) do if f.id == id then return f end end end
local function pilot() T.need("get")().exam.passed = 1 T.need("save")() end
local function hangar() return T.need("get")().list end
add{id = "my-plane:duster", mod = "my-plane", other = "own", ready = pilot, sells = true, permit = true, denied = function() T.need("get")().exam.passed = nil end,
  price = function() return dollars(T.says("Price of the Duster")) end, buy = function() if T.panel() then T.answer("yes") else T.press("Buy the Duster") if T.panel() then T.answer("yes") end end end,
  has = function() return #hangar() end, worth = function() local p = hangar()[1] return T.need("worth")(p) - (p.owed or 0) end,
  sell = function() if hangar()[1] then T.press("Sell it") if T.panel() then T.answer("yes") end end end}

-- ---------------------------------------------------------------- My boat: at a marina, and at a dock of your own (Home and sleep)
local function water(at)                          -- you stand at AT, your boat lies twenty metres off and swims
  return function()
    local q = at or T.need("QUAYS")[1]
    T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return e == vh.native("PLAYER::PLAYER_PED_ID") and {x = q.x, y = q.y, z = q.z} or {x = q.x + 20, y = q.y, z = 0} end)
    T.fake("ENTITY::IS_ENTITY_IN_WATER", true) T.fake("ENTITY::GET_ENTITY_SUBMERGED_LEVEL", 0.1) T.fake("ENTITY::IS_ENTITY_DEAD", false)
    T.fakeVh("road_near", function() return nil end) T.fakeVh("nearby_vehicles", function() return {} end)
  end
end
local function ship() return T.need("get")() end
local function yes(row) if not T.panel() then T.press(row) end if T.panel() then T.answer("yes") end end
local function boat(name) return function() if not ship() then T.need("cfg").wear = false yes("Buy the " .. name) for _ = 1, 40 do if ship() then break end vh.wait(250) end end end end      -- no knocks: what is asked is the money
local DOCK = {x = -4904.5, y = -7184.4, z = 2}    -- abismoramp of grounds.txt
for name, price in pairs({Seashark = 9000, Squalo = 46000}) do      -- one out of the wallet, one out of the account
  add{id = "my-boat:" .. name:lower(), mod = "my-boat", other = "own", sells = true, set = water(), wallet = 15000, price = function() return dollars(T.says("Price of the " .. name)) end,
    buy = function() yes("Buy the " .. name) vh.wait(2500) end, has = function() local b = ship() return b and b.model or "none" end, works = function() return T.says("Boat") == name and T.says("It lies") ~= "-" end,
    worth = function() return T.need("worth")(ship()) end, sell = function() if ship() then yes("Sell it") end end}
end
add{id = "my-boat:berth", mod = "my-boat", other = "own", set = water(), ready = boat("Squalo"), price = function() return T.need("S").cost(150) end, buy = function() T.press("Rent a berth here") end,
  has = function() local b = ship() return b and b.berth and "until " .. b.berth.paid or "none" end, works = function() return T.says("Berth"):find("paid for", 1, true) ~= nil end}
add{id = "my-boat:repair", mod = "my-boat", other = "own", service = true, set = water(), ready = function() boat("Squalo")() local b = ship() T.set("car", nil) T.set("tryAt", 1e18) b.body, b.engine = 0.5, 0.5 T.need("put")(b) end,      -- out of the world, so that the test's own car does not say how whole it is
  price = function() return dollars(T.says("Repairs cost")) end, buy = function() T.press("Repair it") end}
add{id = "my-boat:raise", mod = "my-boat", other = "own", service = true, set = water(), ready = function() boat("Squalo")() local b = ship() b.sunk = true T.need("put")(b) T.set("car", nil) end,
  price = function() return T.need("raiseCost")(ship()) end, buy = function() T.press("Have it raised") end}
-- The dock was bought before; the boat lies there, and the berth is the player's own: free, and it is still that after every load
add{id = "my-boat:dock", mod = "my-boat", with = {"home"}, other = "own", set = water(DOCK), store = '"home.owned":{"abismoramp":true},"home.empty":{"abismoramp":true}', ready = function() T.need("cfg").wear = false local b = {model = "squalo", x = DOCK.x + 20, y = DOCK.y, z = 0, h = 0, body = 1, engine = 1, anchor = true, day = T.need("S").day()} T.need("put")(b) T.set("askAt", 0) vh.wait(2500) end,
  free = true, price = function() return 0 end, buy = function() T.press("Rent a berth here") end, has = function() local b = ship() return b and b.berth and b.berth.own or "none" end,
  works = function() vh.wait(3000) return T.says("Berth"):find("your own, free", 1, true) ~= nil end}

-- ---------------------------------------------------------------- Big jobs, Partner, Crew
add{id = "big-jobs:tool", mod = "big-jobs", set = function() T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = 0}, 90 end) end, ready = function() T.need("plan")(T.need("TARGETS")[1].id) end, price = function() return rowPrice("Buy the tool") end, buy = function() T.press("Buy the tool") end,
  has = function() return T.need("my").tool and 1 or 0 end}

-- ---------------------------------------------------------------- Channel
add{id = "channel:donation", mod = "better-life", part = "channel", service = true, ready = function() T.need("my").anger = {cause = "rumour", level = 2, day = T.need("S").day()} T.need("save")() end,
  price = function() return T.need("S").cost(200) end, buy = function() T.need("answer")("give") end}
add{id = "channel:sponsor", mod = "better-life", part = "channel", gives = true, other = "0", ready = function() local my = T.need("my") my.offer = {id = T.need("W").SPONSORS[1].id, day = T.need("S").day()} T.need("save")() end,
  price = function() return -(T.need("S").wage(T.need("W").SPONSORS[1].pay) // 3) end, buy = function() T.need("accept")() end, has = function() local d = T.need("my").deal return d and d.first or 0 end}

-- ---------------------------------------------------------------- Licence and wallet
local function lic(fn) return function() T.need("choose")("earn", true) fn(T.need("my")) T.need("save")() end end
local function LH() return T.need("H") end
add{id = "licence:renewal", mod = "better-life", part = "licence", other = "none", ready = lic(function(my) my.lic.car = {since = my.days, left = 1} end), price = function() return T.need("PRICE").renew end,
  buy = function() if T.need("my").lic.car.left < 5 then LH().renew("car") end end, has = function() local c = T.need("my").lic.car return c and (c.left > 5 and "renewed" or c.left) or "none" end}
add{id = "licence:card", mod = "better-life", part = "licence", other = "here 0", ready = lic(function(my) my.lic.car = {since = my.days, left = 90} my.card = "lost" end), price = function() return T.need("PRICE").card end,
  buy = function() LH().newCard() end, has = function() return T.need("my").card .. " " .. T.need("my").paper end}
add{id = "licence:papers", mod = "better-life", part = "licence", other = "own", ready = lic(function(my) my.blocked = true end), price = function() return rowPrice("Order new papers") end,
  buy = function() T.press("Order new papers") end, has = function() return tonumber(T.need("my").serial) or 0 end}
add{id = "licence:course", mod = "better-life", part = "licence", other = "own", ready = lic(function(my) my.lic.car = {since = my.days, left = 90} my.points = 6 end), price = function() return T.need("PRICE").course end,
  buy = function() LH().course() end, has = function() return T.need("my").courseOpen and 1 or 0 end}
add{id = "licence:gun", mod = "better-life", part = "licence", other = "own", ready = lic(function() end), price = function() return T.need("PRICE").gun end, buy = function() if not LH().gunWhy() then LH().applyGun() end end,
  has = function() local p = LH().permit() return p and p.check or 0 end}

-- ---------------------------------------------------------------- Gun permits
local function gunner(fn) return function() if not T.need("my").begun then T.need("begin")("zero") end if fn then fn(T.need("my")) T.need("save")() end end end
add{id = "gun-law:course", mod = "better-life", part = "gun-law", other = "own", ready = gunner(), price = function() return 45 end, buy = function() T.need("H").people.enrol("hand") end,
  has = function() return T.need("my").tries.hand and 1 or 0 end}
add{id = "gun-law:permit", mod = "better-life", part = "gun-law", other = "own", ready = gunner(function(my) my.course.hand = my.clock end), price = function() return 97 end,
  buy = function() T.need("H").people.apply("own", "sport", "none") end, has = function() return T.need("my").app.own and "applied" or T.need("my").permit.own and "valid" or "none" end}

-- ---------------------------------------------------------------- Economy
local function rich() T.need("my").score = 800 T.need("save")() end
add{id = "economy:loan", mod = "better-life", part = "economy", gives = true, ready = rich, other = "0", price = function() T.set("cfg", T.need("cfg")) return -T.need("LOANS")[T.need("cfg").loan] end,
  buy = function() T.press("Take the loan") end, has = function() local l = T.need("my").loan return l and l.left or 0 end}
add{id = "economy:repay", mod = "better-life", part = "economy", other = "own", ready = function() rich() T.press("Take the loan") end, price = function() return T.need("my").loan.left end, buy = function() T.press("Pay the loan back now") end,
  has = function() return T.need("my").loan and "a loan" or "none" end, other = "none"}
local function fund() local my = T.need("my") return my.put[T.need("FUNDS")[T.need("cfg").fund].id] // 1 end
add{id = "economy:fund", mod = "better-life", part = "economy", many = true, sells = true, other = "own", price = function() return T.need("AMOUNTS")[T.need("cfg").amount] end, buy = function() T.press("Pay in from my wallet") end, has = function() return fund() // T.need("AMOUNTS")[T.need("cfg").amount] end,
  worth = function() return fund() end, sell = function() while fund() >= 1 do local f = fund() T.press("Pay out to my wallet") calm() if fund() == f then return end end end, off = "skip"}
local function invest(path, button) local i for _, r in ipairs((T.phone("invest", path))) do if r.text == button then i = r end end if not i then error("no " .. button .. " in Invest /" .. path) end click(i) end
add{id = "economy:share", mod = "better-life", part = "economy", many = true, sells = true, other = "own", price = function() return T.need("AMOUNTS")[3] end,
  buy = function() T.need("buyStock", "=invest")(T.need("STOCKS", "=invest")[1], T.need("AMOUNTS")[3]) end, has = function() local h = T.need("my").stock[T.need("STOCKS", "=invest")[1].id] return h and math.floor(h.paid / T.need("AMOUNTS")[3] + 0.5) or 0 end,
  worth = function() local s = T.need("STOCKS", "=invest")[1] return math.floor(T.need("my").stock[s.id].count * T.need("market", "=invest")()[s.id].price + 1e-6) end,
  sell = function() T.need("sellStock", "=invest")(T.need("STOCKS", "=invest")[1], 1) end}
add{id = "economy:term", mod = "better-life", part = "economy", many = true, other = "own", price = function() return 1000 end,
  buy = function() T.need("put", "=invest")(1000, {kind = "term", name = "a fixed deposit", days = 10, rate = 0.01}) end, has = function() return #T.need("my").terms end}

-- ---------------------------------------------------------------- Work: a firm of your own
local function master() T.need("my").jobs = T.need("my").jobs or {} T.need("save")() end
add{id = "work:firm", mod = "better-life", part = "work", other = "own", set = function() T.need("E", "=small").rank = function() return 5 end end, ready = master, price = function() return T.need("S").cost(T.need("PRICE", "=small")) end,
  buy = function() T.need("small").found() end, has = function() return T.need("firm", "=small")() and 1 or 0 end}
add{id = "work:helper", mod = "better-life", part = "work", other = "own", many = true, set = function() T.need("E", "=small").rank = function() return 5 end end, ready = function() T.need("small").found() end,
  price = function() return T.need("S").cost(T.need("HIRE", "=small")) end, buy = function() T.need("small").hire() end, has = function() local f = T.need("firm", "=small")() return f and f.helpers or 0 end}

-- ---------------------------------------------------------------- Phone apps: a thing from the small ads
add{id = "phone:ad", mod = "better-life", part = "phone", other = "own", price = function() return T.need("M", "=more").ads()[1].price end, buy = function() T.need("buyThing", "=more")(T.need("M", "=more").ads()[1]) end,
  has = function() return #T.need("my", "=more").things end}

-- ---------------------------------------------------------------- Match day
local function matchDay()                       -- the next day on which somebody plays, an hour before it
  local S = T.need("S") local day, off = S.day, 0
  S.day = function() return day() + off end T.later(function() S.day = day T.set("kept", nil) end)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_WEEK", function() return S.day() % 7 end)
  while not T.need("today")() and off < 40 do off = off + 1 end
end
for i, k in ipairs({"stand", "seat", "box"}) do
  add{id = "match-day:" .. k, mod = "match-day", other = "own", set = matchDay, price = function() return T.need("S").cost(({20, 45, 150})[i]) end, buy = function() T.need("buy")(k) end,
    has = function() return T.need("my").ticket and T.need("my").ticket.id or "none" end}
end

-- ---------------------------------------------------------------- stakes: they are out while it runs, and either lost in it or yours again
-- has() counts what is out and what is kept for you: whatever breaks it off without your fault, it has to be one of the two or in the purse
add{id = "street-race:stake", mod = "street-race", other = "own", turns = true, death = "lost", off = "skip", price = function() return 500 end,      -- off: it is in the purse by then, see its test.lua
  buy = function() if T.get("race") then return end
    local car = vh.spawn_vehicle(vh.find_model("sultan"), {x = 0, y = 0, z = 0}, 0)
    T.set("car", function() return car end)       -- at the wheel, also between the steps
    local race = {t = {name = "Test", cps = {{x = 9000, y = 9000, z = 0, h = 0}, {x = 9000, y = 9500, z = 0, h = 0}}}, state = "to_start", want = 1, asked = vh.ticks(), i = 1, lap = 1, laps = 1, splits = {0}, field = 1, kind = "race", bet = 500, pays = false, rivals = {{name = "Vega"}}}
    T.set("race", race) T.need("takeStake", "=modes")(race) vh.wait(500) end,
  has = function() local r = T.get("race") return (r and r.stake or 0) + T.need("owed") end}
add{id = "speed-records:stake", mod = "speed-records", other = "own", turns = true, off = "skip", price = function() return 500 end,
  buy = function() if T.get("duel") then return end
    local real, me, v, at = T.need("n"), vh.native("PLAYER::PLAYER_PED_ID"), T.need("_ENV").vh, {x = 0, y = 0, z = 5}
    local GIVES = {GET_VEHICLE_PED_IS_USING = function(e) return e == 902 and 901 or e == me and 500 or nil end, GET_PED_IN_VEHICLE_SEAT = function(e) return e == 901 and 902 or nil end, DOES_ENTITY_EXIST = function() return true end, IS_ENTITY_DEAD = function() return false end,
      GET_ENTITY_COORDS = function(e) return e == 901 and {x = 3.5, y = 0, z = 5} or at end, GET_ENTITY_HEADING = function() return 0.0 end, GET_ENTITY_SPEED = function() return 0.0 end, GET_VEHICLE_ESTIMATED_MAX_SPEED = function() return 60.0 end}
    T.set("n", function(name, ...)              -- both cars stand side by side, as long as you are who sat down in yours
      local short, e = name:match("::(.*)"), (...)
      if short == "GET_VEHICLE_PED_IS_USING" or type(e) == "number" and GIVES[short] then return GIVES[short](e) elseif type(e) ~= "number" then return real(name, ...) end
    end)
    local key = v.model_key v.model_key = function(e) return type(e) == "number" and 1111 or key(e) end
    T.fakeVh("nearby_vehicles", function() return {901} end) T.fakeVh("story_person", function() return false end)
    T.fakeVh("adopt", function() return true end) T.fakeVh("release", function() return true end) T.keep(math) math.random = function() return 0.1 end
    T.need("cfg").stake = 3 T.press("Challenge the car beside you") if T.panel() then T.answer("yes") end vh.wait(300)
    if T.get("duel") then T.get("duel").go, T.get("duel").held = 1e15, nil end end,      -- the lights stay red; these two are numbers and no cars, so nothing is given back
  has = function() local d = T.get("duel") return (d and d.stake or 0) + T.need("owed") end}
add{id = "arena:stake", mod = "arena", other = "own", turns = true, death = "lost", off = "skip", price = function() return 500 end,
  buy = function() T.fakeVh("nearby_people", function() return {} end) T.need("cfg").stake, T.need("cfg").bare = 3, false T.press("Start") vh.wait(300) if T.get("run") then T.get("run").phase, T.get("run").breakTill = "break", 1e15 end end,
  has = function() local r = T.get("run") return r and r.stake or 0 end}
add{id = "match-day:bet", mod = "match-day", other = "own", hour = 33, price = function() return 20 end,      -- a Saturday morning: they play at three
  buy = function() local t = T.need("today")() T.keep(T.need("L")) T.need("L").minute = function() return 45, "break" end local p = T.need("odds")(t) T.need("bet")(t, p[1] > 0.1 and 1 or 3) end, has = function() local b = T.need("my").bet return b and b.stake or 0 end}

-- ---------------------------------------------------------------- Needs
local function hungry() T.till(4000, function() return T.get("values") ~= nil end) for _, k in ipairs({"food", "water"}) do T.need("values")[k] = 0.2 end end
add{id = "needs:medicine", mod = "better-life", part = "needs", ready = function() hungry() T.need("values").cold = 10 end, price = function() return rowPrice("Buy cold medicine") end, service = true, buy = function() T.press("Buy cold medicine") end}
add{id = "needs:shower", mod = "better-life", part = "needs", many = true, ready = hungry, price = function() return rowPrice("Pay for a shower") end, service = true, buy = function() T.press("Pay for a shower") end}
add{id = "needs:kitchen", mod = "better-life", part = "needs", many = true, other = "own", ready = hungry, price = function() return T.need("S").cost(T.need("RECIPES", "=more")[T.need("cfg").recipe][2]) end, buy = function() T.need("X").shop() end,
  has = function() local p = T.need("pantry", "=more")() local r = T.need("RECIPES", "=more")[T.need("cfg").recipe] return p[r[3]] and p[r[3]].n or 0 end}

-- ---------------------------------------------------------------- Shops and counters. The screens are the test's own, the money is real
local function counter(kind, id)
  return function()
    local G, n, has = {}, 0, T.need("_ENV").vh.has
    T.fakeVh("has", function(name) return name:sub(1, 6) == "screen" or has(name) end)
    T.fakeVh("screen", function(spec) n = n + 1 G[n] = spec return n end)
    T.fakeVh("screen_open", function(key, path) G.open = key if G[key] then G[key].view(path) end return true end)
    T.fakeVh("screen_close", function(key) if G.open == key then G.open = nil if G[key] then G[key].on_close("closed") end end end)
    T.fakeVh("screen_refresh", function() end)
    T.fakeVh("street", function() return nil, nil, "Nowhere", "Nowhere" end) T.fakeVh("nearby_people", function() return {} end)
    noon() T.fake("ENTITY::GET_ENTITY_SPEED", 0) T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true)
    local H = T.need("H") local at = H.S.pos(H.S.me())
    H.cfg.soldout, H.cfg.specials, H.cfg.moods = false, false, false
    T.emit("place_found", {["for"] = "shops", list = {{kind = H.BY[kind].kinds[1], what = H.BY[kind].kinds[1], name = "Test " .. kind, x = at.x, y = at.y, ground = at.z}}}) vh.wait(100)
    T.later(function() H.leave() end)
    if STEP == "ready" or STEP == "look" and id ~= "goods" and id ~= "goods-card" then return end
    for _, q in ipairs(H.places()) do if q.kind == kind then H.enter(H.BY[kind], q) end end
    if not H.visit then error("the counter " .. kind .. " does not open") end
    H.view("")
  end
end
local function V() return T.need("H").visit end
local function shopPress(path, text) local i = item(T.need("H").view(path), text) if not i then error("no \"" .. text .. "\" on /" .. path, 2) end click(i) end
local function shelf(id) for _, a in ipairs(V().stock) do if a.id == id or not id and a.hash then return a end end error("not on the shelf: " .. tostring(id)) end
local function basket(id, how) V().how = how or "cash" V().basket[shelf(id).id] = 1 T.need("H").goods.pay(V()) end
local function inBag(hash) local G = T.need("H").goods return G.count(G.bagOf(), hash) or 0 end
-- The shelf is another one ten metres further on: what was bought is known by its hash, not by its place (2026-12-28).
local function ware() return MEMO.ware and math.tointeger(tonumber(MEMO.ware)) or shelf().hash end
local function wares()
  local hash, first = ware(), shelf()
  local n = inBag(hash)
  vh.log(string.format("keep: goods 0x%08X, %d in the bag at %s; first on this shelf 0x%08X %s", hash, n, tostring(V().place.key), first.hash, tostring(first.name)))
  return n
end
local function buyWare(how) if not MEMO.ware then note("ware", shelf().hash) end basket(string.format("%X", ware()), how) end
local function mineOf() return T.need("H").my end
local function atShop(kind, id, more) local t = {id = "shops:" .. id, mod = "better-life", part = "shops", set = counter(kind, id)} for k, v in pairs(more) do t[k] = v end return add(t) end

local function goods(kind)                         -- every article of the shelves, by card and in cash by turns
  return function() local list = {}
    for i, a in ipairs(V().stock) do
      local before = a.hash and inBag(a.hash)
      list[#list + 1] = {name = a.name, price = a.price, buy = function() basket(a.id, i % 3 == 0 and "cash" or "card") end, sum = 1,
        there = function() return not a.hash and (not a.does or mineOf().gadgets[a.does] == true) or a.hash and inBag(a.hash) == before + 1 end}
    end
    return list
  end
end
atShop("market", "market", {many = true, price = function() return shelf().price end, buy = function() basket() end, service = true, every = goods()})
atShop("market", "goods", {many = true, price = function() return shelf().price end, buy = function() buyWare() end, has = wares,      -- into the game's own bag
  undo = function() T.need("_ENV").vh.take_item(ware(), 2) end})
atShop("market", "goods-card", {many = true, price = function() return shelf().price end, buy = function() buyWare("card") vh.wait(4000) end, has = wares,      -- by card: the bank books, the game saves, and only then the bag is filled
  undo = function() T.need("_ENV").vh.take_item(ware(), 2) end})
atShop("food", "food", {service = true, many = true, price = function() return shelf("f_coffee").price end, buy = function() basket("f_coffee") end, every = goods()})
atShop("bar", "bar", {service = true, many = true, price = function() return shelf("b_coffee").price end, buy = function() basket("b_coffee") end, every = goods()})
atShop("pharmacy", "pharmacy", {service = true, many = true, price = function() return shelf("p_tea").price end, buy = function() basket("p_tea") end, every = goods()})
for _, g in ipairs({"finder", "stamps"}) do
  atShop("electronics", "gadget-" .. g, {price = function() return shelf("e_" .. g).price end, buy = function() local a = shelf("e_" .. g) if not a.owned then basket("e_" .. g, g == "finder" and "card" or "cash") end end,
    has = function() return mineOf().gadgets[g] and 1 or 0 end, every = g == "finder" and goods() or nil})
end
local function guns() local list = {} for i, g in ipairs(T.need("LIST", "=guns")) do list[i] = g end return list end
local function gunPrice(g) return T.need("price", "=guns")(V(), g) end
atShop("gun", "gun", {death = "skip", arrest = "skip", other = "own", price = function() return gunPrice(guns()[1]) end, buy = function() V().how = "card" T.need("H").guns.buy(V(), guns()[1]) vh.wait(1500) end,
  has = function() return T.need("has", "=guns")(guns()[1]) == true and 1 or 0 end,
  every = function() local list = {} for i, g in ipairs(guns()) do list[i] = {name = g.name, price = gunPrice(g), buy = function() V().how = "card" T.need("H").guns.buy(V(), g) end, there = function() return T.need("has", "=guns")(g) ~= false end} end return list end})
atShop("pump", "can", {many = true, price = function() return dollars(item(T.need("H").view("snacks"), "A can of fuel") and item(T.need("H").view("snacks"), "A can of fuel").right or item(T.need("H").view(""), "A can of fuel").right) end,
  buy = function() T.need("buyCan", "=pump")(V()) end, has = function() return mineOf().cans or 0 end})
atShop("pump", "fuel", {service = true, ready = function() mineOf().debt = {sum = 47, what = "30 l", place = {kind = "pump", name = "Test pump", x = 0, y = 0, z = 0, key = "t"}, ran = true} T.need("H").save() end,
  price = function() return T.need("H").pump.debtSum() end, buy = function() T.need("H").pump.pay(V()) end})
for i, r in ipairs({"small", "room", "suite"}) do
  atShop("hotel", "hotel-" .. r, {price = function() return math.floor(T.need("H").desks.night(V().place, T.need("ROOMS", "=desks")[i]) * 2 + 0.5) end, buy = function() if not mineOf().room then T.need("H").desks.book(V(), T.need("ROOMS", "=desks")[i], 2) end end,
    has = function() return mineOf().room and mineOf().room.kind or "none" end})
end
local function pawned() local v = V() v.bag = nil for _, t in ipairs(T.need("H").desks.bag(v)) do if not t.hot then return t end end error("nothing the pawn shop takes") end
local function fillBag() for _, g in ipairs({"films", "reading", "finds"}) do for i, x in ipairs(vh.goods(g) or {}) do if i <= 2 then vh.give_item(x.hash, 3) vh.wait(400) end end end end
atShop("pawn", "pawn-sale", {gives = true, service = true, ready = fillBag, price = function() local t = pawned() return -T.need("H").desks.offer(V(), t) end, buy = function() T.need("H").desks.sell(V(), pawned()) vh.wait(4000) end, many = true})
atShop("pawn", "pledge", {gives = true, ready = fillBag, price = function() local t = pawned() return -math.max(1, math.floor(T.need("H").desks.offer(V(), t) * 0.8 + 0.5)) end,
  buy = function() if #mineOf().pledges == 0 then T.need("H").desks.pledge(V(), pawned()) vh.wait(4000) end end, has = function() return #mineOf().pledges end})
atShop("pawn", "pledge-back", {ready = function() fillBag() counter("pawn")() local H = T.need("H") for _, q in ipairs(H.places()) do if q.kind == "pawn" then H.enter(H.BY.pawn, q) end end H.desks.pledge(V(), pawned()) vh.wait(5000) end,
  price = function() local e = mineOf().pledges[1] return math.floor(e.sum * T.need("BACK", "=desks") + 0.5) end, buy = function() local e = mineOf().pledges[1] if e then T.need("H").desks.fetch(V(), e) end end,
  has = function() return #mineOf().pledges == 0 and "fetched" or "there" end})

-- ---------------------------------------------------------------- Injuries: what one carries for later
add{id = "injuries:splint", mod = "better-life", part = "injuries", many = true, death_costs = 500, price = function() return 40 end, set = function() T.set("inside", T.need("CLINICS")[1]) T.later(function() T.set("inside", nil) end) end,
  buy = function() T.need("buy")("splint", "a splint", 40, 2) end, has = function() return T.need("stock").splint end}
add{id = "injuries:treatment", mod = "better-life", part = "injuries", many = true, service = true, price = function() return 20 end, set = function() T.set("inside", T.need("CLINICS")[1]) T.later(function() T.set("inside", nil) end) end,
  buy = function() T.need("injection")() end}

-- ---------------------------------------------------------------- what a death costs, to the dollar, seen on somebody who owns a thing
for i, h in ipairs({{"none", 1, 0}, {"500", 2, 500}, {"2000", 3, 2000}}) do
  add{id = "death:hardcore-" .. h[1], mod = "better-life", part = "outdoors", with = {"hardcore"}, death_costs = h[3], many = true, off = "skip",
    store = '"hardcore.cfg":{"level":4,"regen":1,"damage":1,"breath":1,"bill":' .. h[2] .. "}", price = function() return rowPrice("Provisions for three meals") end, buy = function() T.press("Provisions for three meals") end,
    has = function() return T.need("my").food // 3 end}
end

-- ---------------------------------------------------------------- paid and used up: one entry each
local function service(id, part, t) t.id, t.mod, t.part, t.service = id, "better-life", part, true return add(t) end
service("economy:bill", "economy", {price = function() return 300 end,
  buy = function() if not billed then billed = true T.emit("bill", {from = "Test", what = "a test", amount = 300, kind = "damage"}) vh.wait(300) end T.press("Pay what I can now") end})
service("news:hush", "news", {ready = function() T.need("add")(nil, {text = "A test story", side = -1, weight = 2}) end, price = function() local w = T.need("worst")() return w and T.need("price")(w) or 0 end,
  buy = function() local w = T.need("worst")() if w then T.need("hush")(w) end end, has = function() return T.need("worst")() and "told" or "gone" end})
service("rides:cab-for", "rides", {price = function() return T.need("forPrice")() end, buy = function() T.need("sendFor")("Test", {name = "Test", x = 0, y = 0, z = 0}) end})
service("car-dealer:expert", "car-dealer", {price = function() return 120 end, buy = function() deal = deal or {checked = false, known = {}, ref = "test", o = {hidden = {}}} T.need("H").floor.expert(deal) end})
service("storm:windows", "storm", {ready = function() T.need("st").phase = "warned" T.need("save")() end, set = function() T.need("places").Test = {name = "Test", x = 0, y = 0, z = 0, from = "test"} end,
  price = function() return 120 end, buy = function() T.need("secureAll")() end, has = function() return T.need("st").secured.Test and "shut" or "open" end})
service("traffic-law:course", "traffic-law", {set = function() T.set("driving", true) T.need("S").free = function() return true end end, price = function() return T.need("COURSE") end,
  buy = function() T.set("driving", true) T.need("startCourse")(false) end})

-- ---------------------------------------------------------------- Home and sleep, as it is now (another package works on it)
local function door() local h = T.need("LIST")[1] T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = h.x, y = h.y, z = h.z} end) noon() T.fakeVh("nearby_people", function() return {} end) T.fakeVh("dim", function() end) return h end
local function firstHome() return T.need("owned")[T.need("LIST")[1].id] and 1 or 0 end
local function buyHome() T.need("estate").buy(T.need("LIST")[1]) end
add{id = "home:home", mod = "better-life", part = "home", sells = true, wallet = 20000, set = door, price = function() return T.need("price", "=estate")(T.need("LIST")[1]) end, buy = buyHome, has = firstHome,
  worth = function() return math.min(5000, T.need("worth")(T.need("LIST")[1]) // 2) end, sell = function() T.press("Sell this home") end}
add{id = "home:mortgage", mod = "better-life", part = "home", set = door, price = function() local h for _, x in ipairs(T.need("LIST")) do if not h and T.need("price", "=estate")(x) >= 12000 and T.need("price", "=estate")(x) < 60000 then h = x end end note("k", h.id)
    return math.ceil(T.need("price", "=estate")(h) * T.need("least", "=estate")()) end,
  buy = function() for _, x in ipairs(T.need("LIST")) do if x.id == MEMO.k then T.need("estate").buy(x, 20) end end end,
  has = function() local l = MEMO.k and T.need("loans", "=estate") l = l and next(l) and select(2, next(l)) return l and l.left or 0 end}
add{id = "home:furniture", mod = "better-life", part = "home", set = door, wallet = 20000, ready = buyHome, price = function() return T.need("EXTRAS")[1][3] end, buy = function() T.need("furnish")(T.need("EXTRAS")[1], T.need("LIST")[1]) end,
  has = function() return T.need("has")(T.need("LIST")[1], T.need("EXTRAS")[1][1]) and 1 or 0 end}
add{id = "home:safe", mod = "better-life", part = "home", set = door, wallet = 20000, sells = true, many = true, ready = function() buyHome() vh.wait(3000) for _, e in ipairs(T.need("EXTRAS")) do if e[1] == "safe" then T.need("furnish")(e, T.need("LIST")[1]) end end T.need("cfg").burglars = 0 end,
  price = function() return T.need("cfg").amount end, buy = function() T.press("Put money in") end, has = function() return T.need("safe") // T.need("cfg").amount end, worth = function() return T.need("safe") end,
  sell = function() while T.need("safe") > 0 do local was = T.need("safe") T.press("Take money out") calm() if T.need("safe") == was then return end end end}

-- land, water and air: one of each kind, the plot with a jetty and the stand that you chose yourself. Dear things go through the account, and are sold to a buyer
local function land(id) for _, h in ipairs(T.need("LIST")) do if h.id == id then return h end end error("no land " .. id) end
local function A() return T.need("A", "=estate") end
local function site(id) return function() door() T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = land(id).x, y = land(id).y, z = land(id).z} end) end end
local function buyer(id) T.need("sale", "=estate")[id] = {ask = 1, offer = 7000, days = 3, limit = 7000} end      -- somebody has made an offer
for kind, id in pairs({airstrip = "sundown", helipad = "padcrude", hangar = "ambrosiafield", dock = "abismoramp", boathouse = "lakesidehouse", shop = "unitsouthwind", plot = "buckskinland"}) do
  add{id = "land:" .. kind, mod = "better-life", part = "home", sells = true, set = site(id), price = function() return T.need("price", "=estate")(land(id)) end, buy = function() T.need("estate").buy(land(id)) end,
    has = function() return T.need("owned")[id] and "yours" or "for sale" end, works = function() for _, h in ipairs(T.need("lands", "=grounds")()) do if h.id == id then return A().grounds.count(h) > 0 or h.kind == "shop" or h.kind == "plot" end end end,
    worth = function() buyer(id) return T.need("net", "=estate")(id, 7000) end, sell = function() T.need("accept", "=estate")(id) end}
end
add{id = "land:mortgage", mod = "better-life", part = "home", set = site("padcrude"), price = function() return math.ceil(T.need("price", "=estate")(land("padcrude")) * T.need("least", "=estate")()) end,
  buy = function() T.need("estate").buy(land("padcrude"), 20) end, has = function() local l = T.need("loans", "=estate").padcrude return l and l.left + (l.open or 0) or 0 end}
local function noted() return T.need("of", "=grounds")(land("buckskinland")) end
add{id = "land:jetty", mod = "better-life", part = "home", set = site("buckskinland"), ready = function() T.need("estate").buy(land("buckskinland")) end, price = function() return A().keep.extCost(land("buckskinland"), "jetty", 1) end,
  buy = function() A().keep.build(land("buckskinland"), "jetty", 1) end, has = function() local s = noted() return s.build and "the builders are there" or s.ext and s.ext.jetty and "built" or "nothing" end}
add{id = "land:guest", mod = "better-life", part = "home", gives = true, other = "both", set = site("harbourdock"),      -- somebody pays in cash for a night at your dock
  ready = function() T.need("estate").buy(land("harbourdock")) calm() A().grounds.request(land("harbourdock"), 4, {caught = false, grudge = false}) end,
  price = function() local a = T.need("of", "=grounds")(land("harbourdock")).ask return -math.min(5000, a.sum * a.days) end, buy = function() A().grounds.answer(land("harbourdock"), "yes") end,
  has = function() local s = T.need("of", "=grounds")(land("harbourdock")) return s.guest and "both" or s.ask and "asks" or "nobody" end}

-- ---------------------------------------------------------------- Market apps, as they are now (another session works on them)
local function MH() return T.need("H") end
add{id = "market:car", mod = "better-life", part = "market", sells = true, price = function() return 9400 end, set = function() T.fakeVh("nearby_vehicles", function() return {} end) end,
  buy = function() if #MH().yard.cars == 0 then MH().forecourt.buy({id = "keep", model = "stanier", name = "Stanier", price = 9400}) end end, has = function() return #MH().yard.cars end,
  worth = function() return MH().forecourt.dealer(MH().yard.cars[1]) end, sell = function() local c = MH().yard.cars[1] if c then T.need("sell", "=forecourt")(c) end end}
add{id = "market:conch", mod = "better-life", part = "market", many = true, sells = true, other = "own", price = function() return 250 end, buy = function() MH().conch.buy(250) end, has = function() return T.need("mine", "=conch")().spent // 250 end,      -- mine(): the coins of the one who is played
  worth = function() return MH().conch.dollarsFor(T.need("mine", "=conch")().units, T.need("c", "=conch").price) end, sell = function() MH().conch.sell(1e15) end}
add{id = "market:pass", mod = "better-life", part = "market", price = function() return T.need("S", "=larder").cost(T.need("PASS", "=larder")) end,
  buy = function() if (T.need("st", "=larder").pass or 0) < T.need("S", "=larder").day() then MH().book.pay(T.need("S", "=larder").cost(T.need("PASS", "=larder")), {kind = "pass", text = "Delivery pass"}) end end, has = function() return T.need("st", "=larder").pass or 0 end}

-- ---------------------------------------------------------------- Pet
add{id = "pet:food", mod = "pet", many = true, price = function() return T.need("S", "=pet-life").cost(30) end, buy = function() T.need("L").buyFood() end, has = function() return T.need("L").need().portions // 10 end}
add{id = "pet:cat", mod = "pet", price = function() return T.need("S", "=pet-life").cost(180) end, set = function() T.fakeVh("spawn_ped", function() return nil end) T.set("homes", {vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true)}, "=pet-life") end,
  buy = function() T.need("L").adoptCat() end, has = function() return T.need("L").cat() and 1 or 0 end}

-- ---------------------------------------------------------------- Court office and Court
local function CM() return T.need("M") end
local function openClaim() return CM().find("keep|keep") end
add{id = "court-office:claim", mod = "better-life", part = "court-office", other = "0", ready = function() CM().open{from = "keep", id = "keep", against = "A neighbour", about = "a broken drill", sum = 120, proof = 40, kind = "neighbour"} end,
  price = function() return CM().feeFor(true) end, buy = function() CM().file(openClaim(), true) end, has = function() local c = openClaim() return c and (c.filed and "filed" or "open") or 0 end}
add{id = "court:lawyer", mod = "better-life", part = "court", other = "0", ready = function() T.press("Try it: a summons") end, price = function() return T.need("S").cost(T.need("L").PRICE[1]) end,
  buy = function() T.press("Hire a good lawyer") end, has = function() local c = T.need("my").case return c and (c.lawyer > 0 and "a lawyer" or "alone") or 0 end}

-- ---------------------------------------------------------------- people: friends, the crew, the partner
local function pal(v) T.need("friends")[1] = {name = "Alma", model = "0x1234", v = 50, day = T.need("S").day(), times = 0, nature = 1, job = 1, likes = {6, 8}, birthday = 999999, log = {}} for k, x in pairs(v or {}) do T.need("friends")[1][k] = x end T.need("save")() T.need("build")() end
add{id = "friends:present", mod = "better-life", part = "friends", ready = function() pal() end, price = function() return 50 end, buy = function() T.need("present")() end, has = function() local f = T.need("friends")[1] return f and f.gift and f.v or 0 end}
add{id = "friends:lent", mod = "better-life", part = "friends", ready = function() pal() end, price = function() return 150 end, buy = function() local f = T.need("friends")[1] if not f.owes then T.need("W").agree(f, T.need("W").ASKS[4]) end end,
  has = function() local f = T.need("friends")[1] return f and f.owes and f.owes.sum or 0 end}
local function hand(v) return function() T.need("cfg").back = false T.need("members")[1] = {name = "Dana", model = vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), gun = 1, health = 1, trade = 1, loyal = 70, owed = 0} for k, x in pairs(v or {}) do T.need("members")[1][k] = x end T.need("save")() end end
add{id = "crew:wages", mod = "crew", ready = hand{owed = 2}, price = function() return (T.need("P").owed()) end, buy = function() T.need("P").pay() end, has = function() return T.need("members")[1].owed == 0 and "paid" or "owed" end}
add{id = "crew:bonus", mod = "crew", ready = hand(), price = function() return 100 end, buy = function() T.need("P").bonus(T.need("members")[1]) end, has = function() return T.need("members")[1].loyal end}
add{id = "crew:request", mod = "crew", ready = hand{kind = "money"}, price = function() return 400 end,      -- what the money buys: a second trade. Nobody picks one, the mod ends in between
  buy = function() if T.panel() then return end T.need("P").request(1, T.need("members")[1]) if T.panel() then T.answer("yes") end end, has = function() local m = T.need("members")[1] return not m.done and "nothing" or (m.second or T.panel()) and "a second trade" or "paid for nothing" end}
add{id = "partner:flowers", mod = "partner", price = function() return T.need("S").cost(80) end, buy = function() T.need("L").flowers() end, has = function() return T.need("h", "=partner-life").gift and T.need("h", "=partner-life").mood or 0 end}

-- ---------------------------------------------------------------- Economy: insurance costs by the day and the week; what counts is that it stays
for _, k in ipairs({{"health", "insured"}, {"car", "carInsured"}}) do
  add{id = "economy:insurance-" .. k[1], mod = "better-life", part = "economy", other = "0", free = true, price = function() return 0 end, buy = function() if not T.need("my")[k[2]] then T.need("insure")(k[1] == "car", true) end end,
    has = function() return T.need("my")[k[2]] and 1 or 0 end}
end

-- ---------------------------------------------------------------- Market apps and the car dealers: instalments, the workshop, a tracker, the auction
local function garage(v)                          -- a car of yours that nobody has to spawn
  return function() if #MH().yard.cars > 0 then return end
    local c = MH().yard.add{model = "stanier", name = "Stanier", state = 60, miles = 1000, faults = {}, parts = {}, paid = 9400} for k, x in pairs(v or {}) do c[k] = x end T.need("save", "=yard")() end
end
local function noCars() T.fakeVh("nearby_vehicles", function() return {} end) T.fakeVh("spawn_vehicle", function() return nil end) end
local function mine() return MH().yard.cars[1] end
local function open() local c = mine() return c and MH().forecourt.restOf(c) or 0 end
add{id = "market:instalments", mod = "better-life", part = "market", set = noCars, price = function() return (MH().forecourt.plan(9400, 10)) end,
  buy = function() if not mine() then MH().forecourt.buy({id = "keep", model = "stanier", name = "Stanier", price = 9400}, 10) end end, has = function() local c = mine() return c and c.loan and c.name .. ", " .. c.loan.n .. " of " .. c.loan.each or "none" end}
for _, w in ipairs({{"market:instalment", 18000}, {"market:instalment-account", 0}}) do      -- out of the wallet, and out of the account
add{id = w[1], wallet = w[2], mod = "better-life", part = "market", set = noCars, ready = function() garage()() mine().loan = {each = 799, n = 5, from = T.need("S").day() - 2, last = T.need("S").day()} T.need("save", "=yard")() end,
  price = function() return 799 end, buy = function() if STEP == "buy" and mine().loan.n == 5 and not mine().loan.asked or STEP == "poor" then mine().loan.last = nil T.set("rateDay", 0, "=forecourt") MH().forecourt.day(T.need("S").day()) vh.wait(3000) end end, has = function() local c = mine() return c and c.loan and c.loan.n or 0 end}
end
add{id = "market:payoff", mod = "better-life", part = "market", set = noCars, ready = function() garage()() local d = T.need("S").day() mine().loan = {each = 799, n = 5, from = d, last = d} T.need("save", "=yard")() end,
  price = function() local n = open() return n > 0 and n or 3995 end, buy = function() if open() > 0 then MH().book.pay(open(), {kind = "payoff", id = mine().id, text = "Car paid off"}) end end, has = function() return open() end}
add{id = "market:repair", mod = "better-life", part = "market", set = noCars, ready = garage(), price = function() return MH().cars.repair(mine()) end, buy = function() if mine().state < 90 then T.need("fix", "=forecourt")(mine()) end end,
  has = function() return mine().state end}
add{id = "market:tracker", mod = "better-life", part = "market", set = noCars, ready = garage(), price = function() return MH().tracker.price(mine(), "plain") end,
  buy = function() if MH().tracker.of(mine()) ~= "plain" then MH().book.pay(MH().tracker.price(mine(), "plain"), {kind = "tracker", id = mine().id, fitted = "plain", text = "A tracker"}) end end, has = function() return MH().tracker.of(mine()) or "none" end}
add{id = "market:auction", mod = "better-life", part = "market", set = noCars, price = function() return 8000 end,      -- won, and owed until it is paid
  buy = function() local G = MH().gavel if mine() or MH().book.busy() or #MH().book.due() > 0 then return end
    local l = {no = 500, model = "stanier", name = "Stanier", state = 80, miles = 1000, faults = {}, value = 20000, start = 8000, step = 500, reserve = 0, high = 8000, who = -1, max = 8000, bids = 1, ends = MH().live() - 1, bidders = {}}
    for i = #G.state.list, 1, -1 do G.state.list[i] = nil end G.state.list[1] = l G.step(l, MH().live() + 1) vh.wait(3000) end, has = function() return #MH().yard.cars end}
add{id = "car-dealer:car", mod = "better-life", part = "car-dealer", with = {"market"}, set = noCars, other = "own", poor = 0, ready = function() T.till(20000, function() return T.need("H").garage() ~= nil end) end,
  price = function() local H = T.need("H") local h = H.folk.BY.karin H.ask(h) T.till(15000, function() return #H.stock(h) > 0 end) local o = H.stock(h)[1] note("car", o.id) return H.deal.price(h, H.dealOf(h, o.id)) end,
  buy = function() local H = T.need("H") local h = H.folk.BY.karin if #H.after.mine() > 0 then return end H.ask(h) T.till(15000, function() return H.garage() ~= nil and #H.stock(h) > 0 end) local d = MEMO.car and H.dealOf(h, MEMO.car) if d then H.sign(h, d) end vh.wait(5000) end,
  has = function() return #T.need("H").after.mine() end}
add{id = "car-dealer:instalments", mod = "better-life", part = "car-dealer", with = {"market"}, set = noCars, other = "own", ready = function() T.till(20000, function() return T.need("H").garage() ~= nil end) end,
  price = function() local H = T.need("H") local h = H.folk.BY.karin H.ask(h) T.till(15000, function() return #H.stock(h) > 0 end) local o = H.stock(h)[1] local d = H.dealOf(h, o.id) d.how, d.days = "loan", 10 note("car", o.id) return H.deal.sum(h, d, H.garage().terms).now end,
  buy = function() local H = T.need("H") local h = H.folk.BY.karin if #H.after.mine() > 0 then return end H.ask(h) T.till(15000, function() return H.garage() ~= nil and #H.stock(h) > 0 end) local d = MEMO.car and H.dealOf(h, MEMO.car) if d then d.how, d.days = "loan", 10 H.sign(h, d) end vh.wait(5000) end,
  has = function() local c = T.need("H").after.mine()[1] return c and c.model .. ", " .. tostring(c.days) .. " times " .. tostring(c.each) or 0 end}

-- ---------------------------------------------------------------- papers and permits of the town hall and the driving school
add{id = "city:name", mod = "better-life", part = "city-services", other = "none", ready = atDesk("address", "flat"), price = function() return T.need("NAME", "=desk") end, buy = atDesk("name", "some1"), has = function() return permits().name or "none" end}
add{id = "city:stall", mod = "better-life", part = "city-services", with = {"business"}, other = "own", price = function() return T.need("STALL", "=desk") end, buy = atDesk("stall", "buy"), has = function() return permits().stall or 0 end}
for _, k in ipairs({{"reg", "register"}, {"alc", "licence"}}) do
  add{id = "business:" .. (k[1] == "reg" and "registration" or "alcohol"), mod = "better-life", part = "business", set = onFoot, wallet = 20000,
    ready = function() firstShop(4)() local s = shops()[1] s.law, s.alc = {reg = k[1] ~= "reg", step = 0, by = T.need("S").day() + 9, aby = T.need("S").day() + 9}, nil T.need("save")() end,
    price = function() return T.need("L", "=rules").fee(shops()[1], k[1], true) end, buy = function() T.need("L", "=rules").act(shops()[1], k[2]) vh.wait(1500) end,
    has = function() local s = shops()[1] if k[1] == "reg" then return s.law and s.law.reg == true and 1 or 0 end return s.alc and 1 or 0 end}
end
service("licence:theory", "licence", {ready = lic(function() end), price = function() return T.need("PRICE").theory end, buy = function() if not LH().school.quiz() then T.choose("Licence", "Aircraft") T.press("Take the theory test") end end})
service("licence:order", "licence", {ready = lic(function(my) my.theft = {since = T.need("S").day(), first = 1, paid = 0, orders = {{id = "o1", shop = "Test", what = "a television", sum = 300, due = T.need("S").day() + 4, state = "open"}}} end), price = function() return 300 end,
  buy = function() T.need("Q", "=theft").settle(T.need("my").theft.orders[1]) end})
add{id = "court-office:demand", mod = "better-life", part = "court-office", other = "0", ready = function() CM().open{from = "keep", id = "keep", against = "A neighbour", about = "a broken drill", sum = 120, proof = 40, kind = "neighbour"} end,
  price = function() return CM().demandPrice(false) end, buy = function() CM().demand(openClaim(), false) end, has = function() local c = openClaim() return c and (c.got.demand and "sent" or "open") or 0 end}

-- ---------------------------------------------------------------- planes, the storm, an old map, the animal clinic
local function plane(v) return function() pilot() T.need("cfg").wear = false T.press("Buy the Duster") if T.panel() then T.answer("yes") end vh.wait(3000) for k, x in pairs(v or {}) do hangar()[1][k] = x end T.need("save")() end end
add{id = "my-plane:insurance", mod = "my-plane", other = "?", free = true, ready = plane(), price = function() return 0 end, buy = function() if not hangar()[1].ins then T.need("H").insure(hangar()[1], true) end end, has = function() local p = hangar()[1] return p and p.ins and 1 or p and 0 or "?" end}
add{id = "my-plane:repair", mod = "my-plane", other = "?", ready = plane{body = 0.5, engine = 0.5}, set = function() local h = hangar()[1] if h then h.waits = nil T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = h.x, y = h.y, z = h.z} end) end end, price = function() return T.need("repairCost")(hangar()[1]) end, buy = function() if hangar()[1].body < 1 then T.need("repair")(hangar()[1]) end end,
  has = function() local p = hangar()[1] return p and p.body or "?" end}
add{id = "my-plane:rebuild", mod = "my-plane", other = "?", ready = plane{wreck = true, body = 0, engine = 0}, price = function() return T.need("rebuildCost")(hangar()[1]) end, buy = function() T.need("rebuild")(hangar()[1]) end,
  has = function() local p = hangar()[1] return p and (p.wreck and "a wreck" or "whole") or "?" end}
add{id = "storm:meter", mod = "better-life", part = "storm", ready = function() local st = T.need("st") st.phase, st.level, st.minutes = "warned", 2, 0 T.need("save")() end, set = function() T.need("S").free = function() return true end T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = 0}, 90 end) end,
  price = function() return T.need("S").cost(T.need("PRICE", "=chase")) end, buy = function() T.need("K", "=chase").start() end, has = function() return T.need("st").meter and 1 or 0 end}
add{id = "storm:builder", mod = "better-life", part = "storm", ready = function() T.need("st").damage = {{name = "Test", sum = 400, day = T.need("S").day(), x = 0, y = 0, z = 0}} T.need("save")() end, price = function() return 400 end,
  buy = function() local d = T.need("st").damage[1] if d then T.need("builder")(d) end end, has = function() return #T.need("st").damage == 0 and "whole" or "broken" end}
add{id = "collector:map", mod = "collector", price = function() return T.need("S").cost(T.need("COST", "=maps")) end, buy = function() T.need("maps").buy() end, has = function() return T.need("my", "=maps").id and 1 or 0 end}
add{id = "pet:clinic", mod = "pet", set = function() T.set("CLINIC", {name = "Test", x = 100, y = 200, z = 10}, "=pet-life") end, ready = function() vh.store.set("hurt", 9e9) T.set("hurtTill", 9e9, "=pet-life") end, price = function() return T.need("S", "=pet-life").cost(250) end,
  buy = function() T.need("L").clinic() end, has = function() return T.need("L").hurt() and "hurt" or "well" end}

-- ---------------------------------------------------------------- Prison: bail. The sentence itself is over with a load, so only the money counts
local function cell()                             -- a sentence of three minutes; nobody is moved, the arrest is made up
  for _, f in ipairs({"SET_ENTITY_COORDS_NO_OFFSET", "FREEZE_ENTITY_POSITION", "SET_ENTITY_HEADING"}) do T.fake("ENTITY::" .. f, nil) end
  T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true) T.fake("STREAMING::REQUEST_COLLISION_AT_COORD", nil) T.fakeVh("spawn_object", function() return nil end) T.fakeVh("spawn_ped", function() return nil end)
  T.need("cfg").day = false if not T.get("c") then T.need("begin")(false) end T.till(8000, function() local c = T.get("c") return c and not c.moving end)
end
for _, how in ipairs({"wallet", "bank"}) do
  service("prison:bail-" .. how, "prison", {price = function() cell() local p = T.need("bailPrice")() note("bail", p) return p end, buy = function() if STEP == "buy" and MEMO.paid then return end cell() local c = T.get("c") if c then note("paid", 1) T.need("pay")(how, math.tointeger(tonumber(MEMO.bail))) end vh.wait(5000) end})
end

-- ---------------------------------------------------------------- Two lives: what one owes the other. The other one has spent as much for you, so nothing moves on their side
-- The long way (planner): the loan of chapter two, the debt paid back, and the tin of the years after it
local function long(o) return function() local W = T.need("way") local my = W.my() if my.state ~= "on" and my.state ~= "after" then W.begin() my = W.my() end for k, v in pairs(o) do my[k] = v end my.post, my.sent, my.opened = {}, true, true vh.store.set("way", my) end end
add{id = "planner:loan", mod = "better-life", part = "planner", gives = true, ready = long{ch = 2, phase = "ask"}, price = function() return -5000 end, buy = function() T.need("way").answer("take") end, has = function() return T.need("way").my().debt and "owed" or "nothing" end}
add{id = "planner:debt", mod = "better-life", part = "planner", ready = long{ch = 3, phase = "open", debt = {sum = 6000, lent = 5000}, lent = true}, price = function() return 6000 end, buy = function() T.need("way").settle() end, has = function() return T.need("way").my().debt and "owed" or "nothing" end}
add{id = "planner:tin", mod = "better-life", part = "planner", many = true, ready = long{ch = 8, state = "after", after = {last = 0, next = 1, helped = {}, back = {}, tin = 0, spent = 0}}, price = function() return 1000 end, buy = function() T.need("way").tin(1000) end, has = function() return T.need("way").my().after.tin // 1000 end}
add{id = "two-lives:debt", mod = "better-life", part = "two-lives", other = "-", ready = function() local my = T.need("my") my.jason.owes, my.lucia.due = 300, -300 T.need("save")() end, price = function() return 300 end,
  buy = function() T.need("giveBack")() end, has = function() local my = T.need("my") return T.need("me")() == "jason" and my.jason.owes or "-" end}

-- ---------------------------------------------------------------- Car care and Outdoors: what is paid there and used up
-- You sit at the wheel of a standing car, far from a fuel station; nobody comes in person and nobody asks you to walk. worn(rec) makes the
-- car need what is sold, before every step.
local function atWheel(worn)
  return function()
    local ped = vh.native("PLAYER::PLAYER_PED_ID")
    T.fake("PED::GET_VEHICLE_PED_IS_USING", ped) T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", ped) T.fake("ENTITY::GET_ENTITY_SPEED", 0.0)
    T.fake("ENTITY::DOES_ENTITY_EXIST", true) T.fake("ENTITY::IS_ENTITY_DEAD", false)
    local cfg = T.need("cfg")
    T.keep(cfg) cfg.onfoot, cfg.person = false, false
    T.set("nextTick", 0)
    T.till(4000, function() return T.get("cur") ~= nil end)
    if worn then worn(T.need("cur").rec, T.need("cur")) end
  end
end
service("car-care:wash", "car-care", {set = atWheel(function(rec) rec.dirt = 0.6 end), price = function() return rowPrice("Wash the car") end, buy = function() T.press("Wash the car") end})
service("car-care:roadside", "car-care", {set = atWheel(function(rec) rec.fuel, rec.wear = 0.4, 0.5 end), price = function() return rowPrice("Roadside service ($") end, buy = function() T.press("Roadside service ($") end})
service("car-care:can", "car-care", {many = true, set = atWheel(function(rec) rec.fuel = 0.1 end), price = function() return T.need("CAN") end, buy = function() T.press("Fill up, or use a can") end})
service("car-care:workshop", "car-care", {many = true, set = atWheel(function(rec) rec.oil = 0.9 end), price = function() return 60 end,       -- an ordinary workshop: the price of the list
  buy = function() T.need("life").work("oil", {name = "Test workshop", quality = {price = 1, left = 0}}) end})
service("car-care:storm", "car-care", {set = atWheel(function(_, cur) if STEP ~= "poor" and not MEMO.mended then T.need("_ENV").vh.store.set("storm", {id = "test", key = cur.key, sum = 180}) end end),
  price = function() return 180 end, buy = function() T.press("Have the storm damage mended") note("mended", 1) end})
-- The hunting course is paid once and stays paid, also when you fail it; the spray is used up in half an hour.
add{id = "outdoors:course", mod = "better-life", part = "outdoors", other = "own", price = function() return T.need("S").cost(T.need("H", "=site").course.PRICE) end,
  buy = function() T.need("H", "=site").course.start() end, has = function() return T.need("H", "=site").hunt.my().paid and 1 or 0 end}
service("outdoors:spray", "outdoors", {price = function() return T.need("S").cost(9) end, buy = function() T.need("H", "=site").site.buySpray() end})
-- A camp of yours that is still being put up: the part leaves it alone, and the fee and the permit ask about nothing else.
local function standIn(park)
  local S = T.need("S")
  local at = S.pos(S.me())
  local c = {at = at, fireAt = at, since = vh.ticks(), building = true, park = park}
  T.set("camp", c) T.later(function() if T.get("camp") == c then T.set("camp", nil) end end)
  return c, S
end
service("outdoors:site-fee", "outdoors", {price = function() return T.need("S").cost(T.need("cfg").fee) end, buy = function()
  if T.panel() then return T.answer("pay") end
  if T.get("camp") then return end                -- paid, or asked already
  local c = standIn()
  T.set("sites", {{name = "Test site", x = c.at.x, y = c.at.y}}, "=site")
  T.need("H", "=site").site.pitched(c) vh.wait(1700)
  if T.panel() then T.answer("pay") end
end})
service("outdoors:permit", "outdoors", {price = function() return T.need("S").cost(T.need("cfg").permit) end, buy = function()
  if T.panel() then return T.answer("pay") end
  if T.get("camp") then return end
  local c, S = standIn("Test park")
  T.keep(S) S.person = function(o) return {ped = S.me(), name = o.name} end S.leave = function() end S.room = function() return 3 end
  T.fake("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", nil)
  T.need("ranger")() vh.wait(9500)
  if T.panel() then T.answer("pay") end
end})

-- ---------------------------------------------------------------- the rest of the bank: a loan for something, another policy, a better card
local function MC() return T.need("M").C end
local function earns() local m = T.need("M") T.keep(m) m.known = function() return 20000 end end
add{id = "economy:car-loan", mod = "better-life", part = "economy", gives = true, other = "0", ready = rich, set = earns, price = function() return -10000 end, buy = function() if not T.need("my").loan then MC().borrow("car", 10000) end end,
  has = function() local l = T.need("my").loan return l and l.left or 0 end}
add{id = "economy:insurance-liability", mod = "better-life", part = "economy", other = "0", free = true, price = function() return 0 end, buy = function() if not T.need("my").cover.liability then MC().insure({id = "liability", name = "Liability insurance", price = 15, sub = "Damage"}, true) end end,
  has = function() return T.need("my").cover.liability and 1 or 0 end}
atShop("bank", "bank-card", {price = function() return T.need("LIMITS", "=teller")[2].cost end, buy = function() if mineOf().cardAt < 2 then shopPress("card", T.need("LIMITS", "=teller")[2].name) end end, has = function() return mineOf().cardAt end})

-- ---------------------------------------------------------------- the steps
if LIST then return THINGS end
local thing
for _, t in ipairs(THINGS) do if t.id == THING then thing = t end end
T.case(STEP, function()
  if not thing then error("there is no " .. tostring(THING)) end
  if thing.set then thing.set(T) end
  local function has() put("has", thing.has and thing.has(T) or thing.service and "-") end
  local function twice(press)
    press(T)
    pcall(press, T)                               -- the same frame: a key that bounces, or a row that is grey by now
    vh.wait(400)
    if not thing.many then pcall(press, T) end
    calm()
  end
  if STEP == "ready" then if thing.ready then thing.ready(T) calm() end
  elseif STEP == "look" then calm(6000) has()
  elseif STEP == "buy" then
    local before = thing.has and thing.has(T)
    put("price", thing.price(T))
    twice(thing.buy)
    has()
    if thing.many then put("got", thing.has and thing.has(T) - before or 2)
    elseif thing.has and tostring(thing.has(T)) == tostring(before) then put("got", 0) end      -- nothing came of it
  elseif STEP == "every" then
    for _, a in ipairs(thing.every(T)) do
      calm(3500)                                  -- the bank finishes one booking before it takes the next
      local from = money()
      a.buy()
      vh.wait(300)
      T.till(12000, function() return money() ~= from end) T.till(4000, function() return not a.there or a.there() end) vh.wait(200)
      local paid = from - money()
      local ok = paid == a.price and (not a.there or a.there())
      put("every." .. tostring(a.name):gsub("[=%c]", " "), ok and "ok" or "paid " .. paid .. " for " .. a.price .. (a.there and (a.there() and ", it is there" or ", it is not there") or ""))
    end
  elseif STEP == "works" then put("works", thing.works(T) and true or false)
  elseif STEP == "sell" then
    put("worth", thing.worth(T))
    twice(thing.sell)
    has()
  elseif STEP == "undo" then
    thing.undo(T) calm(8000)
    has()
  elseif STEP == "poor" then pcall(thing.buy, T) calm() has()
  elseif STEP == "denied" then thing.denied(T) pcall(thing.buy, T) calm() has()
  end
end)
