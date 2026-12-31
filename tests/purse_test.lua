-- purse.lua outside the game: a booking that comes, one that comes late, and one that never comes.
--   lua tests/purse_test.lua <a folder with purse.lua>
local file = assert(io.open(arg[1] .. "/purse.lua", "rb"))
local text = file:read("a")
file:close()
local failed, checks = 0, 0
local function expect(ok, what) checks = checks + 1; if not ok then failed = failed + 1; print("FAIL  " .. what) end end

-- A bank of our own: what is asked for is only booked when the test says so.
-- BOOK: with the account book of the menu, where each booking has a number and says whether it still waits.
local function world(account, cash, book)
  local w = {bank = account, cash = cash or 0, asked = {}, done = {}, now = 0, told = 0}
  local store, hears = {}, {}
  local entries, last = {}, 0
  local function write(pot, sum, waits, why) last = last + 1; entries[#entries + 1] = {id = last, mod = "test", pot = pot, sum = sum, waits = waits, why = why} return entries[#entries] end
  local function ask(sum) w.asked[#w.asked + 1] = sum; if book then w.asked[#w.asked] = {sum = sum, e = write("bank", sum, true)} end return true, "asked" end
  local function sumOf(a) return type(a) == "table" and a.sum or a end
  local vh = {
    ticks = function() return w.now end, log = function() end, emit = function(name, v) if name == "untaxed" then w.told = w.told + v.amount end end, has = function() return true end,
    on = function(name, fn) hears[name] = fn end, native = function() return w.who and 1 or nil end, model_key = function() return 1 end, model_name = function() return w.who end,
    store = {get = function(k, d) return store[k] or d end, set = function(k, v) store[k] = v end},
    bank = function() return w.bank end, cash = function() return w.cash end,
    bank_take = function(sum) return ask(-sum) end, bank_add = function(sum) return ask(sum) end,
    cash_take = function(sum) w.cash = w.cash - sum return true end, cash_add = function(sum) w.cash = w.cash + sum; if book then write("cash", sum) end return true end,
    ledger = function(q)
      if not book then return {}, {waits = #w.asked} end
      local list, waits = {}, 0
      for i = #entries, 1, -1 do
        local e = entries[i]
        if (not q.from or e.mod == q.from) and (not q.pot or e.pot == q.pot) then
          if e.waits then waits = waits + 1 end
          if #list < (q.max or 50) then list[#list + 1] = {id = e.id, mod = e.mod, pot = e.pot, sum = e.sum, waits = e.waits, why = e.why} end
        end
      end
      return list, {waits = waits}
    end,
  }
  local function done(what, ok) w.done[#w.done + 1] = (what.name or what.kind) .. (ok and "+" or "-") end
  w.P = load(text, "=purse")()(vh, "test", {goods = done, till = done})
  function w.book(i) local a = table.remove(w.asked, i or 1) if not a then return end w.bank = w.bank + sumOf(a) if type(a) == "table" then a.e.waits = nil end end
  function w.fail(i)                              -- the game does not take it: the menu gives it up and says so in its book
    local a = table.remove(w.asked, i or 1)
    if not a then return end
    a.e.waits = nil
    local e = write("bank", -a.sum, nil, "did not go through")
    if hears.ledger_new then hears.ledger_new("ledger_new", e) end
  end
  function w.takenBack(sum)                       -- a pay-in into the wallet that the game takes back a moment later
    w.cash = w.cash - sum
    local e = write("cash", -sum, nil, "did not go through")
    if hears.ledger_new then hears.ledger_new("ledger_new", e) end
  end
  function w.spawn() hears.player_spawned() end   -- a new body: after a death, in hospital
  function w.left() local t = {} for i, a in ipairs(w.asked) do t[i] = sumOf(a) end return t end
  function w.pass(seconds) for _ = 1, seconds do w.now = w.now + 1000 w.P.tick(w.now) end end
  function w.said() return table.concat(w.done, " ") end
  return w
end

for _, into in ipairs({false, true}) do
  local way, sign = into and "in: " or "out: ", into and 1 or -1
  local function ask(w, name, sum) return (into and w.P.into or w.P.pay)(sum, {kind = "goods", name = name, account = true}) end
  local w = world(50000)
  expect(ask(w, "one", 4000) == nil and w.P.busy(), way .. "asked for") w.pass(2) expect(w.said() == "", way .. "nothing before the account shows it")
  w.book() w.pass(1) expect(w.said() == "one+" and not w.P.busy(), way .. "booked: once")

  w = world(50000) ask(w, "one", 4000) w.pass(17) expect(w.said() == "one-", way .. "never came")
  w.book() w.pass(1) expect(#w.asked == 1 and w.asked[1] == -sign * 4000, way .. "it came late: turned back") w.book() w.pass(130)
  expect(#w.asked == 0 and w.bank == 50000, way .. "and only once")

  -- the natural second try, with the same sum: it belongs to what was bought and is not the late one
  w = world(50000) ask(w, "one", 4000) w.pass(17) w.asked = {} ask(w, "two", 4000) w.pass(1) w.book() w.pass(130)
  expect(w.said() == "one- two+", way .. "the second try goes through")
  expect(#w.asked == 0 and w.bank == 50000 + sign * 4000, way .. "the second try stays booked, " .. w.bank)

  -- both come in the end: one of them is turned back
  w = world(50000) ask(w, "one", 4000) w.pass(17) ask(w, "two", 4000) w.pass(1) w.book() w.pass(3) expect(#w.asked == 1, way .. "one there: nothing is turned back yet")
  w.book() w.pass(1) expect(#w.asked == 1 and w.asked[1] == -sign * 4000, way .. "both there: one is turned back") w.book() w.pass(130)
  expect(#w.asked == 0 and w.bank == 50000 + sign * 4000, way .. "both there: paid for once, " .. w.bank)

  -- another sum in between
  w = world(50000) ask(w, "one", 4000) w.pass(17) ask(w, "two", 1500) w.book(2) w.pass(3) expect(w.said() == "one- two+" and #w.asked == 1, way .. "another sum: its own")
  w.book() w.pass(1) w.book() w.pass(130) expect(#w.asked == 0 and w.bank == 50000 + sign * 1500, way .. "another sum: the late one is still turned back, " .. w.bank)
end

-- ---------------------------------------------------------------- the account book decides, where it knows
for _, into in ipairs({false, true}) do
  local way, sign = into and "the book, in: " or "the book, out: ", into and 1 or -1
  local function ask(w, name, sum) return (into and w.P.into or w.P.pay)(sum, {kind = "goods", name = name, account = true, untaxed = true}) end
  -- another booking of the same size against it in the same moment: the balance stands still, the book knows better
  local w = world(50000, 0, true)
  ask(w, "one", 4000) w.pass(1) w.book() w.bank = w.bank - sign * 4000 w.pass(1)
  expect(w.said() == "one+", way .. "booked, although the balance shows nothing")
  -- you die while it is on its way, and the hospital books its bill in that moment
  w = world(50000, 0, true)
  ask(w, "one", 4000) w.pass(1) w.spawn() w.book() w.bank = w.bank - 900 w.pass(20)
  expect(w.said() == "one+" and #w.asked == 0 and w.bank == 50000 + sign * 4000 - 900, way .. "a death and the hospital's bill: it came, once, " .. w.said())
  -- the game does not take it: over when the book says so, and for good
  w = world(50000, 0, true)
  ask(w, "one", 4000) w.pass(3) expect(w.said() == "", way .. "it waits") w.fail() w.pass(1)
  expect(w.said() == "one-" and not w.P.busy() and w.told == 0, way .. "did not go through: said at once, and what was told is taken back, " .. w.told)
  ask(w, "two", 4000) w.pass(1) w.book() w.pass(130)
  expect(w.said() == "one- two+" and #w.asked == 0 and w.bank == 50000 + sign * 4000, way .. "the next try is its own: nothing is turned back, " .. w.bank)
  -- it still waits after 15 s: not given up while the menu has not given it up
  w = world(50000, 0, true)
  ask(w, "one", 4000) w.pass(40) expect(w.said() == "" and w.P.busy(), way .. "40 s and the book says it waits: still on its way")
  w.book() w.pass(1) expect(w.said() == "one+", way .. "then it comes: booked")
  w = world(50000, 0, true)
  ask(w, "one", 4000) w.pass(301) expect(w.said() == "one-", way .. "five minutes are the end all the same")
end

-- ---------------------------------------------------------------- the wallet: a pay-in that the game takes back
do
  local w = world(50000, 100, true)
  expect(w.P.into(3000, {kind = "goods", name = "sold", text = "Sold: a car"}) == nil and w.said() == "sold+" and w.cash == 3100, "the wallet: paid in, and it is sold")
  w.pass(2) w.takenBack(3000) w.pass(1)
  expect(w.cash == 100 and #w.asked == 1 and w.left()[1] == 3000 and w.said() == "sold+", "the game takes it back: asked for again through the account, and nothing is sold twice")
  w.book() w.pass(130)
  expect(w.bank == 53000 and #w.asked == 0 and w.said() == "sold+" and not w.P.busy(), "it comes: paid once in the end, " .. w.bank)
  -- the account does not take it either: it stays owed, in the store, and is tried once a minute
  w = world(50000, 100, true)
  w.P.into(3000, {kind = "goods", name = "sold"}) w.takenBack(3000) w.pass(1) w.fail() w.pass(30)
  expect(#w.asked == 0 and w.bank == 50000, "the account refuses too: nothing yet") w.pass(40)
  expect(#w.asked == 1, "a minute later it is asked for again") w.book() w.pass(130)
  expect(w.bank == 53000 and #w.asked == 0, "and comes, once, " .. w.bank)
  -- a booking of another mod, of another sum, or an old one is none of ours
  w = world(50000, 100, true)
  w.P.into(3000, {kind = "goods", name = "sold"}) w.takenBack(2000) w.pass(70)
  expect(#w.asked == 0, "another sum that did not go through: none of ours")
  w = world(50000, 100, true)
  w.P.into(3000, {kind = "goods", name = "sold"}) w.pass(61) w.takenBack(3000) w.pass(70)
  expect(#w.asked == 0, "the same sum a minute later: none of ours")
  -- the other one is played when it is owed: it waits for the one it is for
  w = world(50000, 100, true) w.who = "player_jason"
  w.P.into(3000, {kind = "goods", name = "sold"}) w.takenBack(3000) w.who = "player_lucia" w.pass(130)
  expect(#w.asked == 0, "owed to the one, the other is played: nothing is paid to them")
  w.who = "player_jason" w.pass(61) expect(#w.asked == 1, "back: asked for")
end
print((failed == 0 and "PASS" or "FAIL") .. ": " .. checks .. " checks, " .. failed .. " failed")
if failed > 0 then error("purse_test failed") end
