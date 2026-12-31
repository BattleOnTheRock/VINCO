-- book.lua of Market apps outside the game: a wallet, an account, a bank that books a moment later (or never), other bookings in the same
-- moment, a death, and the account book of the menu that knows what became of a booking. What is bought is yours once, and paid once.
--   lua tests/book_test.lua <the folder of the part: .../better-life/parts/market>
local file = assert(io.open(arg[1] .. "/book.lua", "rb"))
local make = assert(load(file:read("a"), "=book"))()
file:close()
local failed, checks = 0, 0
local function expect(ok, what, detail) checks = checks + 1; if not ok then failed = failed + 1; print("FAIL  " .. what .. (detail and " - " .. tostring(detail) or "")) end end
local function copy(v) if type(v) ~= "table" then return v end local t = {} for k, x in pairs(v) do t[k] = copy(x) end return t end

local W, B, H, on
local vh = {store = {}}
function vh.ticks() return W.time end
function vh.has(name) return name ~= "ledger" or W.book ~= nil end
function vh.log() end
function vh.bank() return W.bank end
function vh.cash() return W.cash end
function vh.on(name, fn) on[name] = fn end
function vh.emit(name, v) W.sent[#W.sent + 1] = {name, v} end
function vh.note(v) W.notes[#W.notes + 1] = v end
function vh.store.get(key, default) local v = W.store[key] if v == nil then return default end return copy(v) end
function vh.store.set(key, v) W.store[key] = copy(v) end
function vh.cash_take(n) if W.cash < n then return false, "not enough" end W.cash = W.cash - n return true end
function vh.cash_add(n) if n > 5000 or W.cash + n > 20000 then return false, "the wallet is full" end W.cash = W.cash + n return true end
local function write(sum, why, waits)
  W.last = (W.last or 0) + 1
  W.book[#W.book + 1] = {id = W.last, mod = "market", pot = "bank", sum = sum, why = why, waits = waits}
  return W.book[#W.book]
end
local function fly(sum, why)
  W.asked = W.asked + 1
  local e = W.book and write(sum, why, true)
  if not W.lost then W.flights[#W.flights + 1] = {at = W.time + W.delay, sum = sum, e = e}
  elseif e then W.given[#W.given + 1] = {at = W.time + 20000, e = e} end      -- the menu gives up after 20 s, and says so in its book
  return true, "ok"
end
function vh.bank_take(n, why) return fly(-n, why) end
function vh.bank_add(n, why) return fly(n, why) end
function vh.ledger(q)
  local list, waits = {}, 0
  for i = #W.book, 1, -1 do
    local e = W.book[i]
    if (not q.from or e.mod == q.from) and (not q.pot or e.pot == q.pot) then
      if e.waits then waits = waits + 1 end
      if #list < (q.max or 50) then list[#list + 1] = copy(e) end
    end
  end
  return list, {waits = waits}
end
local function start()                            -- the part starts, with the store as it is
  on = {}
  H = {S = {minute = function() return 600 end}, kept = {}}
  function H.closed() return W.closed end
  function H.who() return W.who end
  function H.money(v) return "$" .. v end
  function H.live() return (W.time - 100000) / 1000 end
  function H.log() end
  B = make(vh, H)
  B.DONE.car = function(d, ok) W.cars[#W.cars + 1] = ok; W.id = d.id end      -- the car is yours (true), or the dealer keeps it (false)
  B.DONE.lot = B.DONE.car
  B.FAIL.lot = function() W.gone = (W.gone or 0) + 1 end
end
local function fresh(book)
  W = {time = 100000, who = "A1", cash = 1000, bank = 60000, flights = {}, given = {}, sent = {}, notes = {}, cars = {}, store = {}, delay = 1000, asked = 0, book = book and {} or nil}
  start()
end
local function step()                             -- half a second
  W.time = W.time + 500
  for i = #W.flights, 1, -1 do
    local f = W.flights[i]
    if W.time >= f.at then W.bank = W.bank + f.sum; if f.e then f.e.waits = nil end table.remove(W.flights, i) end
  end
  for i = #W.given, 1, -1 do
    local g = W.given[i]
    if W.time >= g.at then g.e.waits = nil; write(-g.e.sum, "did not go through"); table.remove(W.given, i) end
  end
  B.tick(W.time)
end
local function run(seconds) for _ = 1, seconds * 2 do step() end end
local function sent(name) local n = 0 for _, e in ipairs(W.sent) do if e[1] == name then n = n + 1 end end return n end
local function yours() local n = 0 for _, ok in ipairs(W.cars) do if ok then n = n + 1 end end return n end
local function case(name, fn)
  local ok, why = pcall(fn)
  if not ok then failed = failed + 1; print("FAIL  " .. name .. ": " .. tostring(why)) end
end

case("without the book: as it was", function()
  fresh(false)
  expect(B.pay(25000, {kind = "car", text = "A car"}) == nil and B.busy() and W.store.deal ~= false and #W.cars == 0, "asked for, written down, and nothing is yours yet")
  run(2)
  expect(yours() == 1 and #W.cars == 1 and W.bank == 35000 and not B.busy() and sent("expense") == 1, "the account shows it: yours, once")
  W.lost = true
  B.pay(25000, {kind = "car", text = "A car"})
  run(46)
  expect(#W.cars == 2 and yours() == 1 and W.bank == 35000, "the bank never shows it: not yours, nothing paid")
end)
case("the book: another booking in the same moment", function()
  fresh(true)
  W.delay = 3000
  B.pay(25000, {kind = "car", text = "A car", id = 7})
  run(1)
  W.bank = W.bank + 30000                         -- a sale elsewhere lands while the bank thinks: the balance alone says "nothing was taken"
  run(4)
  expect(yours() == 1 and #W.cars == 1 and W.bank == 65000, "the account is higher than before, and the book says the payment came: the car is yours", #W.cars)
  expect(W.id == 7, "what was bought keeps its own number: the book's is kept elsewhere", W.id)
  run(200)
  expect(#W.cars == 1 and B.owed() == 0 and sent("expense") == 1, "once, and nothing comes back")
end)
case("the book: you die while it is on its way, and the hospital takes its bill", function()
  fresh(true)
  W.delay = 3000
  B.pay(25000, {kind = "car", text = "A car"})
  run(1)
  B.loaded()                                      -- "player_spawned"
  W.bank = W.bank - 900
  run(30)
  expect(yours() == 1 and #W.cars == 1 and W.bank == 60000 - 25000 - 900, "paid, and the car is yours, although the balance never showed the exact sum", tostring(W.cars[1]))
  expect(sent("expense") == 1 and B.owed() == 0, "told once")
end)
case("the book: the game does not take it", function()
  fresh(true)
  W.lost = true
  B.pay(25000, {kind = "car", text = "A car"})
  run(19)
  expect(#W.cars == 0 and B.busy(), "while the book says it waits, nothing is decided")
  run(2)
  expect(#W.cars == 1 and yours() == 0 and not B.busy(), "the book says it did not go through: said then, not after 45 s")
  W.bank = W.bank - 25000                         -- something else takes the very sum a moment later
  run(60)
  expect(B.owed() == 0 and sent("untaxed") == 0, "what the game never took is not looked for in the account: nothing comes \"back\"", B.owed())
  W.lost = nil
  B.pay(3000, {kind = "car", text = "A cheap one"})      -- out of the account: the wallet is short
  run(3)
  expect(yours() == 1 and W.bank == 60000 - 25000 - 3000, "bought again: once", W.bank)
end)
case("the book: it still waits after 45 seconds", function()
  fresh(true)
  W.delay = 70000
  B.pay(25000, {kind = "car", text = "A car"})
  run(60)
  expect(#W.cars == 0 and B.busy() and W.store.deal ~= false, "not given up while the book says it waits")
  run(12)
  expect(yours() == 1 and #W.cars == 1 and W.bank == 35000, "it came: yours, once")
end)
case("the book: money for you that the game does not take", function()
  fresh(true)
  W.lost = true
  B.give(8000, {text = "A car, sold"})
  run(22)
  W.lost = nil
  expect(B.owed() == 8000 and W.asked == 1 and W.bank == 60000, "it did not go through: still owed, in the store", B.owed())
  expect(#W.store.owed == 1, "and the store says so")
  run(10)
  expect(B.owed() == 0 and W.bank == 68000 and W.asked == 2, "asked once more soon, and there once", W.bank)
  run(120)
  expect(W.bank == 68000 and sent("income") == 1, "once, and told once", sent("income"))
end)
case("the book: money for you, a death and the hospital's bill", function()
  fresh(true)
  W.delay = 3000
  B.give(8000, {text = "A car, sold"})
  run(1)
  B.loaded()
  W.bank = W.bank - 900
  run(120)
  expect(W.bank == 60000 + 8000 - 900 and B.owed() == 0 and W.asked == 1, "there once", W.bank)
end)
case("the book: a lot you won, and a payment the game does not take", function()
  fresh(true)
  W.lost = true
  B.owe(9000, {kind = "lot", text = "Lot 4", till = 1e9})
  run(19)
  W.lost = nil
  expect(#W.cars == 0 and B.busy() and W.bank == 60000, "on its way, as far as anybody knows")
  run(1)
  expect(#W.cars == 0 and W.gone == nil and (#B.due() == 1 or B.busy()), "the book says it did not go through: owed as before, the lot is not lost")
  run(10)
  expect(yours() == 1 and #W.cars == 1 and #B.due() == 0 and W.bank == 51000 and W.asked == 2, "paid at the next try, once", W.bank)
end)
-- ---------------------------------------------------------------- an end while money or a car is in your hands
-- A cell changes nothing for the book: no line of book.lua hears "custody". What it must stand is the new body ("player_spawned") and
-- the bill that the hospital books in the same moment.
for _, book in ipairs({true, false}) do
  local with = book and "the book: " or "without the book: "
  case(with .. "a lot you won, and you die while its payment is on its way", function()
    fresh(book)
    W.delay = 3000
    B.owe(9000, {kind = "lot", text = "Lot 4", till = 1e9})
    run(1)
    expect(B.busy() and #W.cars == 0 and #B.due() == 0, with .. "the lot: asked for, on its way")
    B.loaded()                                    -- you die and wake up
    if book then W.bank = W.bank - 900 end        -- the hospital's bill in the same moment: only the book can tell the two apart
    run(60)
    expect(yours() == 1 and #W.cars == 1 and W.gone == nil and W.asked == 1, with .. "the lot: yours once, asked for once", #W.cars .. " cars, asked " .. W.asked)
    expect(W.bank == 60000 - 9000 - (book and 900 or 0) and #B.due() == 0 and not B.busy(), with .. "the lot: paid once, nothing owed", W.bank)
    run(300)
    expect(#W.cars == 1 and W.bank == 60000 - 9000 - (book and 900 or 0) and W.asked == 1, with .. "the lot: and five minutes later nothing came twice", W.bank)
  end)
  case(with .. "a lot you won, and you die before anybody took the money", function()
    fresh(book)
    W.closed = "Not now"                          -- nothing can be paid at the moment
    B.owe(9000, {kind = "lot", text = "Lot 4", till = 1e9})
    run(2)
    B.loaded()
    run(25)
    expect(#B.due() == 1 and #W.cars == 0 and W.bank == 60000 and W.asked == 0 and W.gone == nil, with .. "owed as before: the death took neither the lot nor a dollar", #B.due())
    local store = copy(W.store)
    W.closed = nil
    run(5)
    expect(yours() == 1 and W.bank == 51000 and #B.due() == 0 and W.asked == 1, with .. "then paid, once", W.bank)
    W.store = store                               -- and the same through a save that was written while it was owed
    W.cars, W.bank, W.asked, W.flights, W.book = {}, 60000, 0, {}, book and {} or nil
    start()
    run(30)
    expect(yours() == 1 and #W.cars == 1 and W.bank == 51000 and W.asked == 1, with .. "loaded while it was owed: still owed, paid once", W.bank)
  end)
  case(with .. "a car from the dealer, paid, and you die before the account shows it", function()
    fresh(book)
    W.delay = 4000
    B.pay(25000, {kind = "car", text = "A car"})
    run(1)
    B.loaded()
    run(60)
    expect(yours() == 1 and #W.cars == 1 and W.bank == 35000 and sent("expense") == 1, with .. "the car is yours once, paid once", W.bank)
  end)
  case(with .. "a car from the dealer, the money never leaves, and you die", function()
    fresh(book)
    W.lost = true
    B.pay(25000, {kind = "car", text = "A car"})
    run(1)
    B.loaded()
    run(330)
    expect(yours() == 0 and #W.cars == 1 and W.bank == 60000 and B.owed() == 0, with .. "no car, no dollar gone, and it was said once", #W.cars)
  end)
end
case("the book after a restart: the number of an old entry says nothing", function()
  fresh(true)
  W.delay = 3000
  B.pay(25000, {kind = "car", text = "A car"})
  run(1)
  local store = copy(W.store)
  expect(store.deal and store.deal.kind == "car", "the store holds the payment")
  W.flights, W.book, W.last = {}, {}, 40           -- another save: nothing on its way, another book
  write(-25000, "something else", nil)
  start()
  run(30)
  expect(#W.cars == 1 and yours() == 0 and W.bank == 60000, "nothing was taken in this save: not yours, and nothing owed", tostring(W.cars[1]))
end)

print(string.format("%s book_test: %d checks, %d failed", failed == 0 and "PASS" or "FAIL", checks, failed))
os.exit(failed == 0 and 0 or 1)
