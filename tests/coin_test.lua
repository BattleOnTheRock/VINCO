-- conch.lua of Market apps outside the game: the coin is one, the coins are each one's own. Bought out of one purse and sold into the
-- other, money moved between the two; and a store from before 1.1, with one heap for both, is taken over without a coin lost.
--   lua tests/coin_test.lua <the folder of the part: .../better-life/parts/market>
local file = assert(io.open(arg[1] .. "/conch.lua", "rb"))
local make = assert(load(file:read("a"), "=conch"))()
file:close()
local failed, checks = 0, 0
local function expect(ok, what, detail) checks = checks + 1; if not ok then failed = failed + 1; print("FAIL  " .. what .. (detail and " - " .. tostring(detail) or "")) end end
local function copy(v) if type(v) ~= "table" then return v end local t = {} for k, x in pairs(v) do t[k] = copy(x) end return t end

local W, K, H
local vh = {store = {}}
function vh.store.get(key, default) local v = W.store[key] if v == nil then return default end return copy(v) end
function vh.store.set(key, v) W.store[key] = copy(v) end
function vh.on() end
function vh.has() return false end                -- no phone here: the rules are what is tested
function vh.note(v) W.notes[#W.notes + 1] = v end
local function start()                            -- the part starts, with the store as it is
  local B = {DONE = {}}
  function B.busy() return false end
  function B.pay(sum, what)                       -- out of the purse of whoever is played, at once
    if W.cash[W.who] < sum then return "Not enough money" end
    W.cash[W.who] = W.cash[W.who] - sum
    what.sum, what.who = sum, W.who
    B.DONE[what.kind](what, true)
  end
  function B.give(sum) W.cash[W.who] = W.cash[W.who] + sum end
  H = {S = {}, book = B, cfg = {news = false}}
  function H.money(v) return "$" .. v end
  function H.add(p, row) p[#p + 1] = row end
  function H.note(app, text) W.notes[#W.notes + 1] = text end
  function H.who() return W.who end
  function H.live() return W.live end
  function H.closed() return nil end
  K = make(vh, H)
end
local function fresh(store) W = {store = {coin = store}, who = "A1", cash = {A1 = 10000, B2 = 10000}, notes = {}, live = 0} start() end
local function held() return (W.store.coin.own[W.who] or {units = 0}).units end      -- as the store has it
local function step(price)                        -- one step of the price, without a wave and without news; PRICE: where it stands before
  if price then K.data.price = price end
  local was = math.random
  math.random = function(a) if a then return 1 end return 0.5 end
  W.live = W.live + 200
  K.tick()
  math.random = was
end

-- a store of 1.0.0: one heap, three orders
fresh({price = 40.0, units = 5000, spent = 210, hist = {40.0}, days = {40.0}, orders = {{no = 1, side = "sell", at = 80, units = 1000}}, next = 0, no = 1})
expect(K.line():find("you hold 5.000", 1, true) ~= nil, "a store of 1.0.0: whoever is played first holds the heap", K.line())
K.order("buy", 1, 100)                            -- something that writes the store
local c = W.store.coin
expect(c.units == nil and c.spent == nil and c.orders == nil and c.own.A1.units == 5000 and c.own.A1.spent == 210 and #c.own.A1.orders == 2, "written down under their name, the old heap is gone, nothing lost", tostring(c.own.A1 and c.own.A1.units))
W.who = "B2"
expect(K.line():find("you hold", 1, true) == nil and K.sell(1000) == "Too little to sell" and W.cash.B2 == 10000, "the other one holds none of it, and cannot sell it", K.line())
W.who = "A1"
start()                                           -- the part starts again with that store
expect(K.line():find("you hold 5.000", 1, true) ~= nil, "started again: still theirs", K.line())

-- each buys and sells out of their own purse
fresh()
expect(K.buy(1000) == nil and W.cash.A1 == 9000 and held() == K.unitsFor(1000, 40.0), "the first buys for $1,000", held())
local a = held()
W.who = "B2"
expect(held() == 0 and K.sell(a) == "Too little to sell" and W.cash.B2 == 10000, "the second has none, and gets nothing for the first one's coins")
expect(K.buy(500) == nil and W.cash.B2 == 9500 and held() == K.unitsFor(500, 40.0) and W.store.coin.own.A1.units == a, "buys their own, the first one's are untouched")
local b = held()
expect(K.sell(b) == nil and W.cash.B2 == 9500 + K.dollarsFor(b, 40.0) and held() == 0 and W.store.coin.own.A1.units == a, "and sells their own: into their own purse", W.cash.B2)
W.who = "A1"
expect(K.sell(a) == nil and W.cash.A1 == 9000 + K.dollarsFor(a, 40.0) and W.cash.B2 == 9500 + K.dollarsFor(b, 40.0), "the first sells theirs: no dollar moved between the two", W.cash.A1)

-- a payment that is booked while the other one is played belongs to the one who paid
fresh()
H.book.DONE.coin({kind = "coin", units = 700, sum = 30, at = 40.0, who = "B2"}, true)
expect(held() == 0 and W.store.coin.own.B2.units == 700, "booked for the one who paid, whoever is played then")

-- an order of the one who is away waits for them; ten old coins become one for both
fresh()
K.buy(1000) a = held()
K.order("sell", 50, a)
W.who = "B2"
K.buy(1000) b = held()
step(60.0)
expect(W.store.coin.own.A1.units == a and #W.store.coin.own.A1.orders == 1 and W.cash.B2 == 9000 and W.cash.A1 == 9000, "the price is there while the other one is played: the order waits, nobody is paid")
W.who = "A1"
step(60.0)
expect(held() == 0 and #W.store.coin.own.A1.orders == 0 and W.cash.A1 == 9000 + K.dollarsFor(a, 60.0) and W.store.coin.own.B2.units == b, "back as the first: carried out, into their purse", W.cash.A1)
K.buy(1000) a = held()
K.order("sell", 50, a)
step(3.5)
expect(W.store.coin.price == 35.0 and held() == a // 10 and W.store.coin.own.B2.units == b // 10 and W.store.coin.own.A1.orders[1].at == 500 and W.store.coin.own.A1.orders[1].units == a // 10, "ten old ones become one: for both of them, and for the orders", W.store.coin.price)

print(string.format("%s coin_test: %d checks, %d failed", failed == 0 and "PASS" or "FAIL", checks, failed))
os.exit(failed == 0 and 0 or 1)
