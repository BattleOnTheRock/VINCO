-- till.lua of Shops and counters outside the game: a wallet and an account for each of the two, a bank that books a moment later (or never),
-- the game's own save right after a booking, a load, a death, a mission. Every path a dollar can take, and what is left at its end.
--   lua tests/till_test.lua <the folder of the part: .../better-life/parts/shops>
local file = assert(io.open(arg[1] .. "/till.lua", "rb"))
local make = assert(load(file:read("a"), "=till"))()
file:close()
local failed, checks = 0, 0
local function expect(ok, what, detail) checks = checks + 1; if not ok then failed = failed + 1; print("FAIL  " .. what .. (detail and " - " .. tostring(detail) or "")) end end
local function copy(v) if type(v) ~= "table" then return v end local t = {} for k, x in pairs(v) do t[k] = copy(x) end return t end

-- ---------------------------------------------------------------- the game
local A, B = 0xA1, 0xB2                           -- the two you can be
local W, T, H, on
local vh = {}
function vh.ticks() return W.time end
function vh.has(name) return name ~= "ledger" or W.book ~= nil end      -- W.book: the account book of the menu, where there is one
function vh.log() end
function vh.model_key() return W.who end
function vh.bank() return W.bank[W.who] end
function vh.cash() return W.cash[W.who] end
function vh.on(name, fn) on[name] = fn end
function vh.emit(name, v) W.sent[#W.sent + 1] = {name, v} end
function vh.note(v) W.notes[#W.notes + 1] = v end
function vh.cash_take(n, why)
  W.why = why
  if W.cash[W.who] < n then return false, "not enough" end
  W.cash[W.who] = W.cash[W.who] - n
  return true
end
function vh.cash_add(n, why)
  W.why = why
  if n > 5000 or W.cash[W.who] + n > 20000 then return false, "the wallet is full" end
  W.cash[W.who] = W.cash[W.who] + n
  return true
end
local function write(sum, why, waits)             -- an entry in the account book
  W.last = (W.last or 0) + 1
  W.book[#W.book + 1] = {id = W.last, mod = "shops", pot = "bank", sum = sum, why = why, waits = waits}
  return W.book[#W.book]
end
local function fly(sum, why)                      -- the bank says yes and books a moment later, into the account of whoever asked
  W.why, W.asked = why, W.asked + 1
  if W.refuse then return false, "no line" end
  local e = W.book and write(sum, why, not W.plain or nil)
  if not W.lost then W.flights[#W.flights + 1] = {at = W.time + W.delay, who = W.who, sum = sum, e = e}
  elseif e then W.given[#W.given + 1] = {at = W.time + 20000, e = e} end      -- the menu gives up after 20 s, and says so in its book
  return true, "ok"
end
function vh.ledger(q)                             -- the newest first, and how many of them still wait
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
function vh.bank_take(n, why) return fly(-n, why) end
function vh.bank_add(n, why) return fly(n, why) end

local function start(store)                       -- the part starts: with nothing, or with the store of a save
  on = {}
  H = {ID = "shops", my = copy(store or {}), tick = {}, S = {me = function() return 1 end}, goods = {bagOf = function() end, count = function() end}}
  function H.save() W.writes = W.writes + 1; W.store = copy(H.my) end
  function H.log() end
  function H.n() end
  function H.money(v) return "$" .. v end
  function H.inMission() return W.mission end
  W.store = copy(H.my)
  T = make(vh, H)
end
local function fresh(cash, bank)
  W = {time = 100000, who = A, cash = {[A] = cash or 1000, [B] = 300}, bank = {[A] = bank or 5000, [B] = 3000}, flights = {}, given = {}, sent = {}, notes = {}, delay = 1000, asked = 0, writes = 0}
  start()
end
local function withBook(cash, bank) fresh(cash, bank) W.book = {} end      -- a menu that keeps the account book and settles each booking in it
local function snapshot() return {store = copy(W.store), cash = copy(W.cash), bank = copy(W.bank), who = W.who} end
local function step()                             -- half a second
  W.time = W.time + 500
  for i = #W.flights, 1, -1 do
    local f = W.flights[i]
    if W.time >= f.at then
      W.bank[f.who] = W.bank[f.who] + f.sum
      if f.e then f.e.waits = nil end
      table.remove(W.flights, i)
      if W.autosave then W.saved = snapshot() end      -- the game saves by itself right after the bank booked
    end
  end
  for i = #W.given, 1, -1 do
    local g = W.given[i]
    if W.time >= g.at then g.e.waits = nil; write(-g.e.sum, "did not go through"); table.remove(W.given, i) end
  end
  for _, fn in ipairs(H.tick) do fn(W.time) end
end
local function run(seconds) for _ = 1, seconds * 2 do step() end end
local function load_(save)                        -- a save is loaded: its money, its store, a part that knows nothing, and what was on its way is gone
  W.cash, W.bank, W.who, W.flights = copy(save.cash), copy(save.bank), save.who, {}
  start(save.store)
end
local function sent(name, what) local n, last = 0, nil for _, e in ipairs(W.sent) do if e[1] == name and (not what or e[2].what == what) then n, last = n + 1, e[2] end end return n, last end
local function buy(sum, how, what, free)          -- answers a table: why (refused at once), done (times), ok, no
  local r = {done = 0}
  r.why = T.pay{sum = sum, what = what or "a test", kind = "shop", how = how, free = free, done = function(ok, no) r.done, r.ok, r.no = r.done + 1, ok, no end}
  return r
end
local function all(who) return W.cash[who] + W.bank[who] end
local function case(name, fn)
  local ok, why = pcall(fn)
  if not ok then failed = failed + 1; print("FAIL  " .. name .. ": " .. tostring(why)) end
end

-- ---------------------------------------------------------------- paying
case("cash", function()
  fresh()
  local r = buy(40, "cash", "a sandwich")
  expect(r.why == nil and r.done == 1 and r.ok == true and W.cash[A] == 960 and W.bank[A] == 5000, "cash: paid at once, the goods at once")
  expect(W.why == "a sandwich", "cash: the account book of the menu hears what it was for", W.why)
  local n, e = sent("expense")
  expect(n == 1 and e.sum == 40 and e.from == "shops", "cash: Economy hears of it once, the sum that was booked")
  r = buy(2000, "cash")
  expect(r.why ~= nil and r.done == 0 and W.cash[A] == 960, "cash: more than you have is refused with a reason, and nothing moves", r.why)
  r = buy(25000, "cash")
  expect(r.why == "Too much for cash. Pay by card" and r.done == 0, "cash: more than a wallet holds", r.why)
end)
case("card", function()
  fresh()
  local r = buy(700, "card", "a television")
  expect(r.why == nil and r.done == 0 and T.busy() and H.my.card ~= nil and W.store.card ~= nil, "card: nothing is handed over while the bank thinks, and the store knows of it")
  expect(W.why == "a television", "card: the bank is told what it is for", W.why)
  expect(buy(10, "card").why == "One moment, the card is still being checked", "card: one at a time")
  run(2)
  expect(r.done == 1 and r.ok == true and W.bank[A] == 4300 and not T.busy() and H.my.card == nil, "card: booked, then handed over, once")
  expect(sent("expense") == 1, "card: told once")
  W.refuse = true
  r = buy(50, "card")
  expect(r.why == "no line" and r.done == 0 and not T.busy() and H.my.card == nil and W.bank[A] == 4300, "card: the bank refuses: its reason, nothing pending, nothing moves", r.why)
  W.refuse = nil
  r = buy(4300, "card")
  expect(r.why == "The card is declined: not enough in the account", "card: the last dollar stays in the account", r.why)
end)
case("never shown, bought again", function()
  fresh()
  W.lost = true
  local r = buy(100, "card", "a ring")
  run(46)
  expect(r.done == 1 and r.ok == false and r.no == "The bank did not answer. Nothing was paid" and W.bank[A] == 5000, "the bank never shows it: nothing handed over, and a reason", r.no)
  W.lost = nil
  local r2 = buy(100, "card", "a ring")
  run(12)
  expect(r2.done == 1 and r2.ok == true and W.bank[A] == 4900, "the same again: handed over once")
  expect(T.owed() == 0 and W.cash[A] == 1000, "the same again: no money back for the old one (you would have the ring and the money)", "wallet " .. W.cash[A] .. ", owed " .. T.owed())
  W.bank[A] = W.bank[A] - 100                      -- the old one is booked after all
  run(12)
  expect(W.cash[A] == 1100 and W.bank[A] == 4800 and T.owed() == 0, "the old one is booked after all: that one comes back", "wallet " .. W.cash[A])
  run(60)
  expect(W.cash[A] == 1100, "and only once")
  expect(all(A) == 6000 - 100, "one ring, paid once", all(A))
end)
case("the old one shows while the new one is checked", function()
  fresh()
  W.lost = true
  buy(100, "card")
  run(46)
  W.lost, W.delay = nil, 4000
  local r = buy(100, "card")
  run(1)
  W.bank[A] = W.bank[A] - 100                      -- the first one, late; the second is still on its way
  run(1)
  expect(r.done == 1 and r.ok == true, "the account is lower by the sum: handed over")
  run(15)
  expect(W.bank[A] == 4800 and W.cash[A] == 1100 and T.owed() == 0, "the second shows too: one of the two comes back", "wallet " .. W.cash[A] .. ", account " .. W.bank[A])
  expect(all(A) == 6000 - 100, "paid once", all(A))
end)
case("money for you lands between a payment and its late booking", function()
  fresh()
  W.lost = true
  buy(100, "card")
  run(46)
  W.lost = nil
  T.give(300, {what = "a sale", to = "bank"})
  run(5)
  expect(W.bank[A] == 5300 and T.owed() == 0, "the sale is in the account")
  W.bank[A] = W.bank[A] - 100
  run(12)
  expect(W.cash[A] == 1100 and T.owed() == 0, "the late booking is still found, and comes back", "wallet " .. W.cash[A])
end)

-- ---------------------------------------------------------------- money for you
case("into the wallet", function()
  fresh()
  T.give(12000, {what = "a car, sold"})
  expect(T.owed() == 12000 and #W.store.owed == 3, "kept in the store until it is there, $5,000 at a time")
  run(1)
  expect(W.cash[A] == 6000, "the first part at once", W.cash[A])
  run(5)
  expect(W.cash[A] == 13000 and T.owed() == 0 and #W.store.owed == 0, "all of it, to the dollar", W.cash[A])
  local n, e = sent("income")
  expect(n == 3 and e.from == "shops" and W.why == "a car, sold", "Economy hears each part once, and the wallet what it is for", n)
  T.give(9000, {what = "more"})
  run(10)
  expect(W.cash[A] == 18000 and W.bank[A] == 9000 and T.owed() == 0, "the wallet holds $20,000: what does not fit goes into the account", "wallet " .. W.cash[A] .. ", account " .. W.bank[A])
  expect(all(A) == 6000 + 21000, "nothing lost, nothing twice", all(A))
end)
case("refused by both", function()
  fresh(19990, 5000)
  W.refuse = true
  T.give(50, {what = "a sale"})
  local writes = W.writes
  run(60)
  expect(T.owed() == 50 and W.cash[A] == 19990 and W.bank[A] == 5000, "the wallet is full and the bank has no line: it waits")
  expect(W.asked >= 5, "and is tried again", W.asked)
  expect(W.writes - writes <= 1, "waiting writes nothing to the disk each time", W.writes - writes)
  W.refuse = nil
  run(10)
  expect(T.owed() == 0 and W.bank[A] == 5050, "the line is back: paid once", W.bank[A])
end)
case("in a mission", function()
  fresh()
  W.mission = true
  T.back(60, "Not handed over: a test")
  run(30)
  expect(W.cash[A] == 1000 and T.owed() == 60, "nothing is given during a mission")
  W.mission = false
  run(2)
  expect(W.cash[A] == 1060 and T.owed() == 0, "and after it, it is there")
  expect(select(2, sent("untaxed")).amount == 60 and sent("income") == 0, "money back is no income")
end)
case("the game saved right after the account took it", function()
  fresh(1000, 5000)
  W.autosave = true
  T.give(500, {what = "Paid into the account", free = true, to = "bank", quiet = true})
  run(3)
  expect(W.bank[A] == 5500 and T.owed() == 0, "paid in")
  local save = W.saved
  expect(save ~= nil and #save.store.owed == 1 and save.bank[A] == 5500, "that save holds the money and the entry both")
  for round = 1, 2 do
    load_(save) W.sent = {}
    run(40)
    expect(W.bank[A] == 5500 and T.owed() == 0, "loaded: not paid a second time (" .. round .. ")", W.bank[A])
    expect(sent("untaxed") == 1, "loaded: Economy hears of it in that save, once (" .. round .. ")", sent("untaxed"))
  end
end)
case("saved while it was on its way", function()
  fresh(1000, 5000)
  W.delay = 3000
  T.give(500, {what = "a sale", to = "bank"})
  run(1)
  local save = snapshot()
  expect(#W.flights == 1 and #save.store.owed == 1 and save.bank[A] == 5000, "on its way, and the store says from which balance")
  load_(save)
  run(10)
  expect(W.asked == 1 and T.owed() == 500, "loaded: it looks first whether the account has it", W.asked)
  run(30)
  expect(W.bank[A] == 5500 and T.owed() == 0, "it has not: paid then, once", W.bank[A])
  run(60)
  expect(W.bank[A] == 5500, "and only once")
end)
case("a death while it is on its way", function()
  fresh(1000, 5000)
  W.delay = 3000
  T.give(500, {what = "a sale", to = "bank"})
  run(1)
  T.loaded()                                       -- "player_spawned"
  run(60)
  expect(W.bank[A] == 5500 and T.owed() == 0, "booked once", W.bank[A])
end)
case("the wallet said yes and the game took it back", function()
  fresh()
  T.give(40, {what = "a ring, sold"})
  run(1)
  expect(W.cash[A] == 1040 and T.owed() == 0, "given")
  W.cash[A] = 1000
  on.ledger_new("ledger_new", {id = 7, mod = "shops", pot = "cash", sum = -40, why = "did not go through"})
  expect(T.owed() == 40 and #W.store.owed == 1, "the account book says it did not go through: owed again, and in the store")
  run(12)
  expect(W.cash[A] == 1040 and T.owed() == 0 and sent("income") == 1, "given again, told once", sent("income"))
  on.ledger_new("ledger_new", {id = 8, mod = "economy", pot = "cash", sum = -40, why = "did not go through"})
  on.ledger_new("ledger_new", {id = 9, mod = "shops", pot = "cash", sum = -40, why = "a ring, sold"})
  on.ledger_new("ledger_new", {id = 10, mod = "shops", pot = "cash", sum = 40, why = "did not go through"})
  on.ledger_new("ledger_new", "nonsense")
  expect(T.owed() == 0, "another part's booking, one that went well, a payment: nothing")
  T.give(40, {what = "a ring, sold"}) T.give(40, {what = "a chain, sold"})
  run(5)
  expect(W.cash[A] == 1120 and T.owed() == 0, "two of the same sum")
  W.cash[A] = 1080
  on.ledger_new("ledger_new", {id = 11, mod = "shops", pot = "cash", sum = -40, why = "did not go through"})
  expect(T.owed() == 40, "one of two of the same sum did not go through: one is owed again", T.owed())
  run(12)
  expect(W.cash[A] == 1120 and T.owed() == 0, "and given")
end)

-- ---------------------------------------------------------------- a load in the middle of a payment
case("loaded while the card was checked", function()
  fresh()
  W.autosave = true
  local r = buy(250, "card", "a watch")
  run(2)
  expect(r.done == 1 and r.ok, "paid and handed over")
  local save = W.saved                             -- that save holds the booking, and the watch came a moment after it
  expect(save.store.card ~= nil and save.bank[A] == 4750, "the save: booked, and the store says a card was being checked")
  load_(save)
  run(12)
  expect(W.cash[A] == 1250 and W.bank[A] == 4750 and T.owed() == 0, "loaded: the watch is not in it, the money comes back to the dollar", W.cash[A])
  run(60)
  expect(W.cash[A] == 1250, "and only once")
  fresh()
  W.delay = 3000
  buy(250, "card")
  run(1)
  load_(snapshot())                                -- saved before the bank booked: nothing was taken
  run(60)
  expect(W.cash[A] == 1000 and W.bank[A] == 5000 and T.owed() == 0 and W.store.card == nil, "saved before it was booked: nothing comes back, and nothing is left in the store")
end)
case("you die while the card is checked", function()
  fresh()
  W.delay = 3000
  local r = buy(250, "card")
  run(1)
  T.loaded()
  run(12)
  expect(r.done == 0 and W.bank[A] == 4750 and W.cash[A] == 1250 and T.owed() == 0, "booked, and never handed over: back to the dollar", W.cash[A])
end)

-- ---------------------------------------------------------------- the two of them
case("each has their own money", function()
  fresh()
  W.mission = true
  T.back(60, "Not handed over: a test")
  run(2)
  W.who, W.mission = B, false
  run(30)
  expect(W.cash[B] == 300 and W.bank[B] == 3000 and T.owed() == 60, "the other one is played: what is owed to the first is not theirs", W.cash[B])
  T.give(15, {what = "a sale"})
  run(2)
  expect(W.cash[B] == 315 and T.owed() == 60, "what is theirs comes meanwhile", W.cash[B])
  W.who = A
  run(10)
  expect(W.cash[A] == 1060 and T.owed() == 0, "back as the first: there it is", W.cash[A])
  H.my.owed[1] = {sum = 5, what = "old", kind = "sale"}
  W.who = B
  run(10)
  expect(W.cash[B] == 320, "an entry of an older version has no name: whoever is played gets it", W.cash[B])
end)
case("a card, and the other one's account", function()
  fresh()
  W.delay = 3000
  local r = buy(100, "card")
  run(1)
  W.who = B                                        -- their account is $2,000 lower: that proves nothing
  run(1)
  expect(r.done == 0 and T.busy(), "the other one's account does not say the card went through")
  W.who = A
  run(3)
  expect(r.done == 1 and r.ok == true and W.bank[A] == 4900 and W.bank[B] == 3000, "in their own account it shows")
  fresh()
  W.lost = true
  buy(1000, "card")
  run(46)
  W.who, W.bank[B] = B, 4000                       -- exactly the sum lower, by chance
  run(10)
  expect(T.owed() == 0 and W.cash[B] == 300, "a payment that never showed is not looked for in the other one's account", W.cash[B])
  fresh()
  W.delay, W.autosave = 3000, false
  buy(1000, "card")
  run(1)
  local save = snapshot()
  save.who, save.bank[B] = B, 4000
  load_(save)
  run(30)
  expect(T.owed() == 0 and W.cash[B] == 300, "a card of the run before is not looked for in the other one's account either", W.cash[B])
end)

-- ---------------------------------------------------------------- the account book of the menu decides, where it knows
case("the book: another booking in the same moment", function()
  withBook()
  W.delay = 3000
  local r = buy(100, "card", "a ring")
  run(1)
  W.bank[A] = W.bank[A] + 500                      -- a wage comes in while the card is checked: the balance alone says "nothing was taken"
  run(4)
  expect(r.done == 1 and r.ok == true and W.bank[A] == 5400, "the account is higher than before, and the book says the card came: handed over", tostring(r.ok) .. ", " .. r.done)
  run(120)
  expect(r.done == 1 and T.owed() == 0 and all(A) == 6000 + 500 - 100, "once, and nothing comes back", all(A))
end)
case("the book: the game does not take it", function()
  withBook()
  W.lost = true
  local r = buy(100, "card", "a ring")
  run(19)
  expect(r.done == 0 and T.busy(), "while the book says it waits, nothing is decided")
  run(2)
  expect(r.done == 1 and r.ok == false and r.no == "The bank did not answer. Nothing was paid", "the book says it did not go through: said at once, not after 45 s", r.no)
  W.lost = nil
  W.bank[A] = W.bank[A] - 100                      -- something else takes the same sum a moment later
  run(30)
  expect(T.owed() == 0 and W.cash[A] == 1000, "what the game never took is not looked for in the account: nothing comes \"back\"", W.cash[A])
  local r2 = buy(100, "card", "a ring")
  run(3)
  expect(r2.done == 1 and r2.ok == true and all(A) == 6000 - 200, "bought again: once", all(A))
end)
case("the book: it still waits after 45 seconds", function()
  withBook()
  W.delay = 70000                                  -- the menu holds the mods back, the game is asked late
  local r = buy(100, "card", "a ring")
  run(60)
  expect(r.done == 0 and T.busy() and W.store.card ~= nil, "not given up while the book says it waits")
  run(12)
  expect(r.done == 1 and r.ok == true and W.bank[A] == 4900 and T.owed() == 0, "it came: handed over, once")
  T.give(500, {what = "a sale", to = "bank"})
  run(60)
  expect(T.owed() == 500 and W.asked == 2, "money for you that still waits is not paid a second time", W.asked)
  run(15)
  expect(T.owed() == 0 and W.bank[A] == 5400, "and is there, once", W.bank[A])
end)
case("the book: you die while the card is checked, and the hospital takes its bill", function()
  withBook()
  W.delay = 3000
  local r = buy(250, "card", "a watch")
  run(1)
  T.loaded()
  W.bank[A] = W.bank[A] - 900                      -- the hospital
  run(12)
  expect(r.done == 0 and W.bank[A] == 5000 - 900 - 250 and W.cash[A] == 1250 and T.owed() == 0, "taken, never handed over, and the balance says nothing: back to the dollar", W.cash[A])
  run(60)
  expect(W.cash[A] == 1250, "once")
  withBook()
  W.lost = true
  buy(250, "card", "a watch")
  run(1)
  T.loaded()
  W.bank[A] = W.bank[A] - 250                      -- the hospital takes the very sum
  run(60)
  expect(W.cash[A] == 1000 and T.owed() == 0 and W.store.card == nil, "the game never took the card, the hospital took as much: nothing comes back", W.cash[A])
end)
case("the book: a death and the hospital's bill while money for you is on its way", function()
  withBook()
  W.delay = 3000
  T.give(500, {what = "a sale", to = "bank"})
  run(1)
  T.loaded()
  W.bank[A] = W.bank[A] - 900
  run(60)
  expect(W.bank[A] == 5000 + 500 - 900 and T.owed() == 0 and W.asked == 1, "there once, although the balance never showed the sum", W.bank[A])
  expect(sent("income") == 1, "told once", sent("income"))
end)
case("the book: money for you that the game does not take", function()
  withBook()
  W.lost = true
  T.give(500, {what = "a sale", to = "bank"})
  run(22)
  W.lost = nil
  expect(T.owed() == 500 and W.asked == 1, "it did not go through: still owed")
  run(10)
  expect(T.owed() == 0 and W.bank[A] == 5500 and W.asked == 2, "asked once more soon, and there once", W.bank[A])
  run(60)
  expect(W.bank[A] == 5500, "once")
end)
case("the book: paid by one, and the other is played when it comes", function()
  withBook()
  W.delay = 3000
  local r = buy(100, "card", "a ring")
  run(1)
  W.who = B
  run(50)
  expect(r.done == 1 and r.ok == false and r.no == "The one who paid is not here. The money goes back", "nothing is handed over to the other one", r.no)
  expect(W.bank[A] == 4900 and T.owed() == 100 and W.cash[B] == 300, "the money was taken, and is owed to the one who paid")
  run(400)
  W.who = A
  run(10)
  expect(W.cash[A] == 1100 and T.owed() == 0 and all(A) == 6000, "minutes later they are back: there it is", W.cash[A])
end)
case("the book of another menu: entries that never waited say nothing", function()
  withBook()
  W.delay = 3000
  W.plain = true                                   -- booked without a ticket: the balance decides
  local r = buy(100, "card", "a ring")
  run(1)
  expect(r.done == 0 and T.busy(), "an entry that does not wait is no proof that the money was taken")
  run(4)
  expect(r.done == 1 and r.ok == true and W.bank[A] == 4900, "as without a book: handed over when the account shows it")
end)

print(string.format("%s till_test: %d checks, %d failed", failed == 0 and "PASS" or "FAIL", checks, failed))
os.exit(failed == 0 and 0 or 1)
