-- Market apps, the money. Every dollar of the four apps goes through here.
--   up to $5,000   out of the wallet, or out of the account when the wallet is short; above it always out of the account
--   the account    a booking is only asked for, and shows a moment later. So what is bought is written down first ("deal" in the
--                  store) and is yours when the account shows the sum: a crash, a death or a load in between charges nothing twice
--   your money     B.give() keeps a list ("owed") until each sum is really there; it goes through missions and restarts
--   due            what you agreed to before (a lot you won, an instalment): tried until it is paid, or its time is over
--   the book       the account book of the menu (vh.ledger, in testing) knows what became of a booking of the account: it waits, the game
--                  did not take it, or it came. Where it knows, it decides; the balance, in which other bookings show too, where it does not
--                  (tests/book_test.lua, outside the game)

return function(vh, H)
  local B = {DONE = {}, FAIL = {}}
  local EDGE, MOST = 5000, 2000000
  local deal = vh.store.get("deal", false)       -- {kind, sum, from, into, text, ...}, one at a time
  local owed = vh.store.get("owed", {})          -- {sum, text, kind, app, wait}
  local due = vh.store.get("due", {})            -- {kind, sum, text, till, ...}
  if type(deal) ~= "table" then deal = false else deal.entry = nil end      -- the number of an entry in the book of the run before says nothing here
  if type(owed) ~= "table" then owed = {} end
  if type(due) ~= "table" then due = {} end
  local strict, till = true, vh.ticks() + 20000  -- after a start or a load only the exact sum counts: it may be the account of another save
  local LONG = 255000                            -- as long as the book says "it waits", nothing is given up: five minutes in all
  local late                                     -- a payment given up; the bank may still book it: then it goes back
  local nextGive = 0
  local gave = {}                                -- what went into the wallet a moment ago: the game may still say that it did not book it
  local money = H.money
  -- Each character has a purse of their own: what one of them ordered, owes or is owed waits while you are the other.
  local function theirs(o) return o.who == nil or o.who == H.who() end

  local function bank() return vh.has("bank") and vh.bank() or nil end
  -- The account book. booked: right after the bank said yes, the number of that entry while it waits for its turn. fate: "waits", "came",
  -- "failed" or nil: the book cannot tell (an older menu, a booking that never waited, the book of another save).
  local function booked(sum)
    if not vh.has("ledger") then return end
    local list = vh.ledger{from = "market", pot = "bank", max = 1}
    local e = type(list) == "table" and list[1]
    return type(e) == "table" and e.waits == true and e.sum == sum and e.id or nil
  end
  local function fate(id, sum)
    if not id or not vh.has("ledger") then return end
    local list = vh.ledger{from = "market", pot = "bank", max = 12}
    local failed = false
    for _, e in ipairs(type(list) == "table" and list or {}) do      -- the newest first
      if e.id == id then return e.waits and "waits" or failed and "failed" or "came" end
      if e.why == "did not go through" and e.sum == -sum then failed = true end
    end
  end
  function B.funds(sum)                          -- is there enough for it, where it would be taken from
    local b = (bank() or 0) - 1                  -- the last dollar stays in the account
    return sum <= EDGE and (vh.cash() or 0) >= sum or b >= sum
  end
  function B.busy() return deal ~= false end
  function B.promised(kind) local s = 0 for _, o in ipairs(due) do if o.kind == kind then s = s + o.sum end end return s end
  function B.owed() local s = 0 for _, o in ipairs(owed) do s = s + o.sum end return s end
  function B.why(sum) return H.closed() or deal and "One moment, the bank is busy" or sum > MOST and "The bank moves $2,000,000 at a time" or not B.funds(sum) and "Not enough money" or nil end
  local function keep() vh.store.set("deal", deal); vh.store.set("owed", owed); vh.store.set("due", due) end
  local OF = {car = "car", rate = "car", fix = "car", payoff = "car", bring = "car", tow = "car", back = "car", lot = "car", basket = "food", pass = "food", tip = "people", tracker = "car"}
  local function spent(d)                        -- once it is really paid
    if d.free then return vh.emit("untaxed", {from = "market", amount = -d.sum, what = d.text, t = H.S.minute()}) end
    vh.emit("expense", {from = "market", what = d.text, sum = d.sum, kind = OF[d.kind] or "shop", t = H.S.minute()})
  end

  -- What an older save does not turn back is written down (receipts.lua, H.receipts), with what "undo" needs to know.
  local KEPT = {car = "car", lot = "car", fix = "fix", payoff = "payoff", basket = "basket", pass = "pass", coin = "coin", tracker = "tracker"}
  local function done(d, ok)
    local kind = ok and H.receipts and KEPT[d.kind]
    local data = kind and H.kept[kind](d)
    B.DONE[d.kind](d, ok)
    if data then H.receipts.bought(kind, d.sum, d.text, data, kind == "car" and "car-" .. tostring(data.id) or nil) end
  end
  -- WHAT: {kind, text, free, ...}: DONE[kind](what, ok) is called once, now or when the account shows it. free: no shopping, so no
  -- sales tax. Answers why not, or nil: paid or on its way.
  function B.pay(sum, what)
    sum = math.floor(sum)
    if sum < 1 then return "Nothing to pay" end
    local no = B.why(sum)
    if no then return no end
    what.sum, what.who = sum, H.who()
    if sum <= EDGE and (vh.cash() or 0) >= sum then
      local ok, why = vh.cash_take(sum, what.text)
      if not ok then return tostring(why) end
      H.log("%s: $%d out of the wallet", what.kind, sum)
      spent(what)
      done(what, true)
      return
    end
    if not vh.has("bank_take") then return "The account can't be reached" end
    what.from = bank()
    deal, strict, till = what, false, vh.ticks() + 45000
    keep()
    local ok, why = vh.bank_take(sum, what.text)
    H.log("%s: $%d out of the account: %s", what.kind, sum, tostring(why))
    if not ok then deal = false; keep(); return tostring(why) end
    what.entry = booked(-sum)
  end

  -- Money for the player. O: {text, free, app, sold = {kind, data, key} for the receipts}; kind for Economy: "sale" when left out.
  function B.give(sum, o)
    sum = math.floor(sum)
    if sum < 1 then return end
    owed[#owed + 1] = {sum = math.min(sum, MOST), text = o.text, free = o.free, app = o.app, kind = o.kind or "sale", sold = o.sold, who = o.who or H.who()}
    keep()
    nextGive = math.min(nextGive, vh.ticks())
  end
  local function tellEconomy(o)
    if o.again then return end
    if o.free then vh.emit("untaxed", {from = "market", amount = o.sum, what = o.text, t = H.S.minute()}) else vh.emit("income", {from = "market", what = o.text, sum = o.sum, kind = o.kind, t = H.S.minute()}) end
  end
  local function given(o)
    if o.again then return end                   -- told when it was paid the first time
    if H.receipts and type(o.sold) == "table" then H.receipts.sold(o.sold.kind, o.sum, o.text, o.sold.data, o.sold.key) end
    vh.note{kind = "receipt", title = o.app or "Market apps", text = o.text, amount = "+ " .. money(o.sum)}
  end
  local function giveTick(now)
    if #owed == 0 or deal or now < nextGive then return end
    nextGive = now + 10000
    local at
    for i, x in ipairs(owed) do if theirs(x) then at = i break end end
    if not at then return end
    local o = owed[at]
    local small = o.sum <= EDGE
    if small then
      local ok, why = vh.cash_add(o.sum, o.text)
      if ok then
        table.remove(owed, at); keep(); nextGive = now + 1500; tellEconomy(o)
        gave[#gave + 1] = {o = o, at = now}
        if #gave > 6 then table.remove(gave, 1) end
        return given(o)
      end
      H.log("the wallet does not take $%d: %s", o.sum, tostring(why))      -- full: then into the account
    end
    local b = bank()
    if not b or not vh.has("bank_add") then return end
    table.remove(owed, at)
    deal, strict, till = {kind = "give", into = true, sum = o.sum, from = b, o = o, who = H.who()}, false, now + 45000
    keep()
    local ok, why = vh.bank_add(o.sum, o.text)
    H.log("$%d into the account: %s", o.sum, tostring(why))
    if not ok then deal = false; table.insert(owed, 1, o); keep() else deal.entry = booked(o.sum) end
  end
  -- The game took what we paid into the wallet and says a moment later that it did not book it: owed again, and told nobody twice.
  vh.on("ledger_new", function(_, v)
    if type(v) ~= "table" or v.mod ~= "market" or v.why ~= "did not go through" then return end
    local sum = tonumber(v.sum) or 0
    for i = #gave, 1, -1 do
      local g = gave[i]
      if vh.ticks() - g.at > 60000 then table.remove(gave, i)
      elseif sum < 0 and -sum == g.o.sum then
        table.remove(gave, i)
        g.o.again = true
        table.insert(owed, 1, g.o)
        keep()
        return H.log("$%d did not go through, it is owed again", g.o.sum)
      end
    end
  end)
  B.DONE.give = function(d, ok)
    if ok then tellEconomy(d.o); return given(d.o) end      -- told once, when it is there: it may take a second try
    table.insert(owed, 1, d.o)                    -- not there after 45 s: once more, a little later; at once when the game said no
    nextGive = vh.ticks() + (d.failed and 5000 or 30000)
    keep()
  end

  -- What was agreed to before. O: {kind, text, till = seconds played, ...} -> DONE[kind](o, true), or FAIL[kind](o) when its time is over.
  function B.owe(sum, o) o.sum, o.who = math.floor(sum), o.who or H.who(); due[#due + 1] = o; keep() end
  function B.due() return due end
  function B.forgive(test) for i = #due, 1, -1 do if test(due[i]) then table.remove(due, i) end end keep() end
  local function dueTick()
    for i, o in ipairs(due) do
      if deal then return end
      if not theirs(o) then                        -- asked for when they are played again
      elseif B.why(o.sum) == nil then
        table.remove(due, i)
        keep()
        o.due = true
        if B.pay(o.sum, o) then table.insert(due, i, o); keep() end
        return
      elseif H.live() > (o.till or 0) then
        table.remove(due, i)
        keep()
        return B.FAIL[o.kind](o)
      end
    end
  end

  local function dealTick(now)
    if late and not deal and theirs(late) then    -- while another booking is on its way the account says nothing about the old one
      local b = bank()
      if b and late.from - b == late.sum then vh.emit("untaxed", {from = "market", amount = -late.sum, what = "Booked too late", t = H.S.minute()}); B.give(late.sum, {text = "Booked too late, back to you", free = true}); late = nil
      elseif now > late.till then late = nil end
    end
    if not deal then return end
    if not theirs(deal) then till = math.max(till, now + 45000) return end      -- another account: it says nothing about this booking
    local b = bank()
    if not b then return end
    local moved = deal.into and b - deal.from or deal.from - b
    local f = fate(deal.entry, deal.into and deal.sum or -deal.sum)
    local there
    if f == "came" then there = true              -- the book knows: whatever else was booked in the same moment
    elseif f == "failed" then there = false       -- the game did not take it, and never will
    else
      if strict then there = moved == deal.sum else there = moved * 2 >= deal.sum end      -- something else may be booked in the same moment
      if not there and now <= till + (f == "waits" and LONG or 0) then return end
    end
    local d = deal
    deal = false
    d.entry, d.failed = nil, f == "failed" or nil
    if there and late then late.from = late.from + (d.into and d.sum or -d.sum) end      -- this one came: the old one is looked for from here on
    if not there and not d.into and not strict and f ~= "failed" then late = {from = d.from, sum = d.sum, till = now + 120000, who = d.who} end
    keep()
    H.log("%s: $%d %s", d.kind, d.sum, there and "booked" or "never came")
    if not there and d.due then due[#due + 1] = d; return keep() end      -- owed as before, and tried again
    if there and not d.into then spent(d) end
    if B.DONE[d.kind] then done(d, there) end
  end
  function B.tick(now)                           -- what is on its way is looked at always, new bookings wait for the end of a mission
    dealTick(now)
    if H.closed() then return end
    giveTick(now)
    dueTick()
  end
  function B.loaded() late = nil; if deal then strict, till = true, vh.ticks() + 20000 end nextGive = vh.ticks() + 5000 end
  return B
end
