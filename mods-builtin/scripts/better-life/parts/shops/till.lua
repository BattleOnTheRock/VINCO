-- The till: every dollar of the part goes through here.
--   pay       out of the wallet at once, or by card. The bank books a moment later, so the goods are handed over when the account shows it
--   give      money for you, into the wallet up to $5,000 at a time, else into the account; kept in the store until it is there
--   a crash, a load or a stop between the card and the goods: what was paid for and never handed over comes back
--   proof     the game saves by itself 0.1 s after the bank booked, so a save can hold the payment and not the thing the game gave a moment later.
--             For 20 seconds it is kept what must be there; when it is not after a load, the money comes back
--   two lives each of the two has a wallet and an account of their own: what is owed to one waits until they are played, and a booking is
--             only looked for in the account it was made in
--   the book  the account book of the menu (vh.ledger, in testing) knows what became of a booking of the account: it waits, the game did
--             not take it, or it came. Where it knows, it decides; the balance, in which other bookings show too, decides where it does not
-- Tax and what a machine charges are Economy's: it sees the money go by itself.
-- tests/till_test.lua walks every way a dollar can take here, outside the game: a bank that never answers, a save, a load, a death.
return function(vh, H)
  local T = {}
  local my, S = H.my, H.S
  my.owed = type(my.owed) == "table" and my.owed or {}
  local card                                      -- {sum, from, till, o}: a payment the bank has not shown yet
  local orphan = type(my.card) == "table" and my.card or nil      -- one of the run before
  if orphan then orphan.id = nil end              -- the number of an entry in the book of that run says nothing here
  local orphanTill, late, nextGive = vh.ticks() + 20000, nil, 0
  my.proof = type(my.proof) == "table" and my.proof or nil      -- {sum, from, what, must}
  local proofTill, proofAt = vh.ticks() + 20000, my.proof and vh.ticks() + 3000 or nil      -- proofAt: a save was loaded, look then
  local WALLET, MOST = 20000, 2000000
  local LONG = 255000                             -- as long as the book says "it waits", nothing is given up: five minutes in all
  local whoWas
  local function who()                            -- which of the two you are, as long as the game says it
    local p = S.me()
    local key = p and vh.model_key(p)
    if key then whoWas = string.format("%X", math.type(key) == "integer" and key or 0) end
    return whoWas
  end
  local function theirs(o) return o.who == nil or o.who == who() end
  T.who = who

  local function bank() return vh.has("bank") and vh.bank() or nil end
  T.bank = bank
  -- The account book. booked: right after the bank said yes, the number of that entry while it waits for its turn. fate: "waits", "came",
  -- "failed" or nil: the book cannot tell (an older menu, a booking that never waited, the book of another save).
  local function booked(sum)
    if not vh.has("ledger") then return end
    local list = vh.ledger{from = H.ID, pot = "bank", max = 1}
    local e = type(list) == "table" and list[1]
    return type(e) == "table" and e.waits == true and e.sum == sum and e.id or nil
  end
  local function fate(id, sum)
    if not id or not vh.has("ledger") then return end
    local list = vh.ledger{from = H.ID, pot = "bank", max = 12}
    local failed = false
    for _, e in ipairs(type(list) == "table" and list or {}) do      -- the newest first
      if e.id == id then return e.waits and "waits" or failed and "failed" or "came" end
      if e.why == "did not go through" and e.sum == -sum then failed = true end
    end
  end
  function T.cash() return vh.cash() or 0 end
  function T.funds(how) return how == "card" and math.max(0, (bank() or 0) - 1) or math.min(WALLET, T.cash()) end      -- the last dollar stays in the account
  function T.why(sum, how)
    if sum < 1 then return "Nothing to pay" end
    if how == "card" then
      if card then return "One moment, the card is still being checked" end
      if not bank() or not vh.has("bank_take") then return "The card machine has no line to the bank" end
      if sum > MOST then return "The bank moves $2,000,000 at a time" end
      return T.funds(how) < sum and "The card is declined: not enough in the account" or nil
    end
    if sum > WALLET then return "Too much for cash. Pay by card" end
    return T.cash() < sum and (T.funds("card") >= sum and "Not enough cash. Pay by card" or "Not enough money") or nil
  end
  local function told(o, sum)
    if o.free then vh.emit("untaxed", {amount = -sum, what = o.what}) else vh.emit("expense", {from = "shops", what = o.what, sum = sum, kind = o.kind or "shop"}) end
  end
  -- O: {sum, what, kind, how, free, done = function(ok, why)}. Answers why not, or nil: paid, or on its way. done is called once.
  -- It may answer what the game has to hold from now on: {gun = key}, {items = {{hash, count, price, name}}}, {ammo = kind, count} or {cash = dollars}.
  function T.pay(o)
    local sum = math.floor(o.sum + 0.5)
    local no = T.why(sum, o.how)
    if no then return no end
    if o.how ~= "card" then
      local ok, why = vh.cash_take(sum, o.what)
      if not ok then return tostring(why) end
      H.log("%s: %d dollars in cash", o.what, sum)
      told(o, sum)
      o.done(true)
      return
    end
    card = {sum = sum, from = bank(), till = vh.ticks() + 45000, o = o, who = who()}
    my.card = {sum = sum, from = card.from, what = o.what, who = card.who}
    H.save()
    local ok, why = vh.bank_take(sum, o.what)
    H.log("%s: %d dollars by card: %s", o.what, sum, tostring(why))
    if not ok then card, my.card = nil, nil; H.save() return tostring(why) end
    card.id = booked(-sum)
  end
  function T.busy() return card ~= nil end
  -- O: {what, kind, free, to = "bank", quiet, who = whose it is, else whoever is played now}
  function T.give(sum, o)
    sum = math.floor(sum + 0.5)
    while sum > 0 do
      local part = o.to == "bank" and math.min(sum, MOST) or math.min(sum, 5000)
      my.owed[#my.owed + 1] = {sum = part, what = o.what, kind = o.kind or "sale", free = o.free, to = o.to, quiet = o.quiet, who = o.who or who()}
      sum = sum - part
    end
    H.save()
    nextGive = math.min(nextGive, vh.ticks())
  end
  function T.back(sum, what, whose) my.proof = nil T.give(sum, {what = what, free = true, who = whose}) end
  function T.owed() local s = 0 for _, o in ipairs(my.owed) do s = s + o.sum end return s end

  local putting                                   -- {o, from, till}: on its way into the account
  local gave = {}                                 -- {o, at}: what the wallet took a moment ago
  local waitTill = vh.ticks() + 20000             -- after a start or a load: what was on its way into the account then is looked for first
  local function there(o, quiet)
    if o.again then return end                    -- told when it was given the first time
    if o.free then vh.emit("untaxed", {amount = o.sum, what = o.what}) else vh.emit("income", {from = "shops", what = o.what, sum = o.sum, kind = o.kind}) end
    if not o.quiet and not quiet then vh.note{kind = "receipt", title = "Shops and counters", text = o.what, amount = "+ " .. H.money(o.sum)} end
  end
  local function drop(o) for i, x in ipairs(my.owed) do if x == o then table.remove(my.owed, i) return end end end
  -- The game saves by itself right after the bank booked, and a death or a load forgets what was on its way: the save can hold the money in
  -- the account and the entry that says it is still owed. So an entry says from which balance it went (o.from, in the store before the
  -- bank is asked), and for 20 seconds after a start or a load the exact sum on top of that means: it is there already.
  local function before(now)
    local b, any = bank(), false
    for i = #my.owed, 1, -1 do
      local o = my.owed[i]
      if o.from then
        if b and theirs(o) and b - o.from == o.sum then
          table.remove(my.owed, i)
          H.save()
          H.log("%d dollars were in the account already", o.sum)
          there(o, true)
        elseif now > waitTill then o.from = nil else any = true end
      end
    end
    if not any then waitTill = nil end
    return any
  end
  local function giveTick(now)
    if putting then
      local b = bank()
      local f = fate(putting.id, putting.o.sum)
      if f == "came" or f == nil and not putting.strict and b and theirs(putting.o) and (b - putting.from) * 2 >= putting.o.sum then
        if late and late.who == putting.o.who then late.from = late.from + putting.o.sum end      -- the account is that much higher than a payment that never showed left it
        drop(putting.o)
        H.save()
        there(putting.o)
        putting, nextGive = nil, now + 1000
      elseif f == "failed" then                   -- the game did not take it, and never will: once more, soon
        putting.o.from = nil
        putting, nextGive = nil, now + 5000
      elseif f == "waits" then
        if now > putting.till + LONG then putting, nextGive = nil, now + 20000 end
      elseif putting.strict then putting = nil    -- after a death the book cannot tell: the balance is looked at (before)
      elseif now > putting.till then              -- never came: once more, and then into the wallet
        putting.o.tries = (putting.o.tries or 0) + 1
        if putting.o.tries >= 3 then putting.o.to = nil end
        putting, nextGive = nil, now + 20000
      end
      return
    end
    if waitTill and before(now) then return end
    local o
    for _, x in ipairs(my.owed) do if theirs(x) then o = x break end end      -- what is owed to the other one waits for them
    if not o or card or now < nextGive or H.inMission() then return end
    nextGive = now + 8000
    if o.to ~= "bank" and o.sum <= 5000 then
      local ok, why = vh.cash_add(o.sum, o.what)
      if ok then
        drop(o)
        H.save()
        nextGive = now + 1000
        gave[#gave + 1] = {o = o, at = now}
        if #gave > 6 then table.remove(gave, 1) end
        return there(o)
      end
      H.log("the wallet does not take %d dollars: %s", o.sum, tostring(why))
    end
    local b = bank()
    if not b or not vh.has("bank_add") then return end
    if o.from ~= b then o.from = b; H.save() end
    local ok, why = vh.bank_add(o.sum, o.what)
    H.log("%d dollars into the account: %s", o.sum, tostring(why))
    if ok then putting = {o = o, from = b, till = now + 45000, id = booked(o.sum)} end
  end
  -- The wallet said yes, and a moment later the game did not take the money after all: the account book of the menu says so. It is owed again.
  vh.on("ledger_new", function(_, v)
    if type(v) ~= "table" or v.mod ~= H.ID or v.why ~= "did not go through" then return end
    local sum = tonumber(v.sum) or 0
    for i = #gave, 1, -1 do
      local g = gave[i]
      if vh.ticks() - g.at > 60000 then table.remove(gave, i)
      elseif sum < 0 and -sum == g.o.sum then
        table.remove(gave, i)
        g.o.again = true
        table.insert(my.owed, 1, g.o)
        H.save()
        nextGive = math.min(nextGive, vh.ticks() + 2000)
        return H.log("%d dollars did not go through: owed again", g.o.sum)
      end
    end
  end)
  local function missing(m, sum)                  -- how much of the money has nothing to show for it; nil: cannot be told yet
    if m.cash then return T.cash() == m.cash - sum and sum or 0 end
    local me = S.me()
    if not me then return end
    if m.gun then return H.n("WEAPON::HAS_PED_GOT_WEAPON", me, m.gun, 0, false) == false and sum or 0 end
    if m.ammo then local n = tonumber((H.n("WEAPON::GET_PED_AMMO_BY_TYPE", me, m.ammo))) return n and (n < m.count and sum or 0) or nil end
    local inv, back = H.goods.bagOf(), 0
    if not inv then return end
    for _, w in ipairs(m.items or {}) do
      local n = H.goods.count(inv, w.hash)
      if n and n < w.count then back = back + math.min(w.count - n, w.n) * w.price end
    end
    return math.min(sum, back)
  end
  local function proofTick(now, b)
    local p = my.proof
    if not p then return end
    if proofAt and now >= proofAt and #my.owed == 0 and not putting then
      local back = p.from - b == p.sum and missing(p.must, p.sum) or 0
      if back >= 1 then H.log("%s: paid in this save, but not in it: %d dollars back", tostring(p.what), back); T.back(back, "Never handed over: " .. tostring(p.what)) end
      my.proof, proofAt = nil, nil
      H.save()
    elseif now > proofTill then my.proof, proofAt = nil, nil; H.save() end
  end
  local function cardTick(now)
    local b = bank()
    if not b then return end
    proofTick(now, b)
    if late then                                  -- while another payment is on its way the account says nothing about the old one:
      if now > late.till then late = nil          -- taken for it, the same thing bought again came with its money back
      elseif not card and theirs(late) and late.from - b == late.sum then T.back(late.sum, "Booked too late: " .. late.what, late.who); late = nil end
    end
    if orphan then                                -- nobody knows any more what it was for: it goes back, if it was taken at all
      local f = fate(orphan.id, -orphan.sum)
      if f == "came" or f == nil and theirs(orphan) and orphan.from - b == orphan.sum then H.log("paid before the start and never handed over: %d dollars", orphan.sum); T.back(orphan.sum, "Never handed over: " .. tostring(orphan.what), orphan.who); orphan, my.card = nil, nil; H.save()
      elseif f == "failed" or now > orphanTill + (f == "waits" and LONG or 0) then orphan, my.card = nil, nil; H.save() end
      return
    end
    if not card then return end
    local f, mine = fate(card.id, -card.sum), theirs(card)
    local ok
    if f == "failed" then ok = false              -- the game did not take it, and never will
    elseif f == "came" then
      if not mine and now <= card.till then return end      -- taken out of the account of the one who is not played now: a moment for them to be back
      ok = mine
    else
      ok = mine and (card.from - b) * 2 >= card.sum      -- something else may be booked in the same moment; the other one's account says nothing
      if not ok and now <= card.till + (f == "waits" and LONG or 0) then return end
    end
    local c = card
    card, my.card = nil, nil
    H.save()
    H.log("%s: the card %s", c.o.what, ok and "went through" or f == "came" and "went through for the one who is away" or "never went through")
    if ok then
      if late and late.who == c.who then late.from = late.from - c.sum end      -- the old one is looked for below what this one took
      told(c.o, c.sum)
      local must = c.o.done(true)
      if type(must) == "table" then my.proof, proofTill, proofAt = {sum = c.sum, from = c.from, what = c.o.what, must = must}, now + 20000, nil; H.save() end
    elseif f == "came" then                       -- paid by the one who is away now: nothing is handed over, and the money is theirs again
      T.back(c.sum, "Never handed over: " .. c.o.what, c.who)
      c.o.done(false, "The one who paid is not here. The money goes back")
    else
      if f ~= "failed" then late = {from = c.from, sum = c.sum, till = now + 120000, what = c.o.what, who = c.who} end      -- the bank may still book it
      c.o.done(false, "The bank did not answer. Nothing was paid")
    end
  end
  H.tick[#H.tick + 1] = function(now) cardTick(now); giveTick(now) end
  function T.loaded()                             -- a load: the account may be another one, so only the exact sum counts
    if card then orphan = my.card; orphan.id = card.id; card = nil end      -- the book is the same after a death: it still knows that booking
    if my.proof then proofAt, proofTill = vh.ticks() + 3000, vh.ticks() + 20000 end
    if putting and putting.id then putting.strict = true else putting = nil end
    orphanTill, late, nextGive = vh.ticks() + 20000, nil, vh.ticks() + 5000
    waitTill, gave = vh.ticks() + 20000, {}
  end
  function T.ways(v)                              -- the row that says how you pay
    return {text = v.how == "card" and "Pay by card" or "Pay cash", sub = "Cash " .. H.money(T.cash()) .. " · Account " .. H.money(bank() or 0), right = "change", on = function()
      v.how = v.how == "card" and "cash" or "card"
      H.refresh()
    end}
  end
  return T
end
