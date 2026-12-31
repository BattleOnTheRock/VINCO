-- Sums a wallet can't hold. Out: from the wallet when it is enough there, else from the account. In: up to $5,000 into the wallet, more
-- into the account, and what a full wallet does not hold. A booking of the account is only asked for; what it was for happens when the
-- account shows it, that of the one who paid. It is written down ("deal"), so a crash or a death loses nothing. The same file lies in
-- Small businesses, Car trade, My plane and My boat.
--   local P = load(vh.read_file("purse.lua"), "=purse")()(vh, "business", DONE, minute)      minute(): the minute of the game, for "untaxed"
--   P.pay(sum, what), P.into(sum, what): nil when it is done or on its way, else why not. what = {kind = "...", untaxed = true, text = what it is for,
--   wallet = only from the wallet, account = only through the account, ...}
--   DONE[what.kind](what, ok) once, when it is there, or never came; P.tick(now) once a second; P.busy()
return function(vh, ID, DONE, minute)
  local P = {}
  local deal = vh.store.get("deal", nil)
  deal = type(deal) == "table" and type(deal.kind) == "string" and tonumber(deal.sum) and tonumber(deal.from) and deal or nil
  local strict, till = deal ~= nil, vh.ticks() + 15000      -- strict: after a load only the exact sum counts, the account may be another save's
  local BACK, other = 2100, nil                    -- ms; when the other one was seen last
  local late                                       -- given up after 15 s: {sum, from, into, till}. When the account shows it after all, it is turned back
  local function bank() return vh.has("bank") and vh.bank() or nil end
  -- The account book of the menu knows each booking by itself. entryOf: right after the bank said yes, the number of our entry while it
  -- waits for its turn. fate: "waits", "came", "failed", or nil when the book cannot tell (an older menu, a booking that never waited,
  -- the book of another save): then the balance decides, as before.
  local entry                                      -- the number of the booking that is on its way; in memory only, a load has another book
  local LONG = 285000                              -- ms more while the book says it still waits: five minutes in all
  local function entryOf(sum)
    if not vh.has("ledger") then return end
    local list = vh.ledger{from = ID, pot = "bank", max = 1}
    local e = type(list) == "table" and list[1]
    return type(e) == "table" and e.waits == true and e.sum == sum and e.id or nil
  end
  local function fate(id, sum)
    if not id or not vh.has("ledger") then return end
    local list = vh.ledger{from = ID, pot = "bank", max = 12}
    local failed = false
    for _, e in ipairs(type(list) == "table" and list or {}) do      -- the newest first
      if e.id == id then return e.waits and "waits" or failed and "failed" or "came" end
      if e.why == "did not go through" and e.sum == -sum then failed = true end
    end
  end
  -- The wallet says yes at once, and the game may still take a pay-in back seconds later: the account book then writes "did not go
  -- through". What it was for has happened by then (the car is sold), so the money is owed again and goes through the account, as often
  -- as it takes. Nothing is called a second time: the kind "purse:again" has no DONE.
  local ins = {}                                   -- {sum, text, at, payer}: the last pay-ins into the wallet
  local again = vh.store.get("purse_again", nil)   -- {sum, text, payer}: taken back by the game, still owed
  again = type(again) == "table" and again or {}
  local againAt = 0
  local function owe(sum, text, payer) again[#again + 1] = {sum = sum, text = text, payer = payer}; vh.store.set("purse_again", again) end
  local function who()                             -- each of the two has an account
    local ped = vh.native("PLAYER::PLAYER_PED_ID")
    local key = ped and vh.model_key(ped)
    local name = tostring(key and vh.model_name(key) or ""):lower()
    return name:find("jason", 1, true) and "jason" or name:find("lucia", 1, true) and "lucia" or nil      -- a costume is no new person
  end
  local function over(what, ok) if DONE[what.kind] then DONE[what.kind](what, ok) end end
  local function booked(sum, what, into, before)
    what.sum, what.from, what.into, what.payer = sum, before, into, who()
    deal, strict, till = what, false, vh.ticks() + 15000
    vh.store.set("deal", deal)
    entry = entryOf(into and sum or -sum)
  end
  local function untaxed(sum, what) if what.untaxed then vh.emit("untaxed", {from = ID, amount = sum, what = what.text or ID, t = minute and minute() or nil}) end end
  function P.busy() return deal ~= nil end
  function P.pay(sum, what)
    sum = math.floor(sum)
    if deal then return "Your last payment is still on its way" end
    what.sum = sum
    if sum < 1 then return over(what, true) end
    if what.wallet or not what.account and sum <= 20000 and (vh.cash() or 0) >= sum then      -- wallet: only from there
      local ok, why = vh.cash_take(sum, what.text)
      if not ok then return tostring(why) end
      untaxed(-sum, what)
      return over(what, true)
    end
    local b = bank()
    if not b or not vh.has("bank_take") then return "Not enough in your wallet" end
    if b <= sum then return "Not enough money: neither in the wallet nor in the account" end
    if sum > 2000000 then return "The bank moves $2,000,000 at a time" end
    local ok, why = vh.bank_take(sum, what.text)
    vh.log(string.format("%s: %s, %d from the account: %s", ID, what.kind, sum, tostring(why)))
    if not ok then return tostring(why) end
    booked(sum, what, false, b)
    untaxed(-sum, what)
  end
  function P.into(sum, what)
    sum = math.floor(math.min(2000000, sum))
    if deal then return "Your last payment is still on its way" end
    what.sum = sum
    if sum < 1 then return over(what, true) end
    if sum <= 5000 and not what.account and (vh.cash() or 0) + sum <= 20000 and vh.cash_add(sum, what.text) then
      ins[#ins + 1] = {sum = sum, text = what.text, at = vh.ticks(), payer = who()}
      if #ins > 6 then table.remove(ins, 1) end
      untaxed(sum, what)
      return over(what, true)
    end
    local b = bank()
    if not b or not vh.has("bank_add") then return "The account can't be reached" end
    local ok, why = vh.bank_add(sum, what.text)
    vh.log(string.format("%s: %s, %d into the account: %s", ID, what.kind, sum, tostring(why)))
    if not ok then return tostring(why) end
    booked(sum, what, true, b)
    untaxed(sum, what)
  end
  local function turnBack(now)                     -- what it was for did not happen, so the money may not stay where it went
    local b = bank()
    if not b then return end
    if (late.into and b - late.from or late.from - b) == late.sum then
      local ok = late.into and vh.bank_take(late.sum) or not late.into and vh.bank_add(late.sum)
      vh.log(string.format("%s: %d booked too late, turned back: %s", ID, late.sum, tostring(ok)))
      if ok then for _, sum in ipairs({late.sum, -late.sum}) do untaxed(sum, {untaxed = true, text = "Booked too late"}) end late = nil end
    end
    if late and now > late.till then late = nil end
  end
  local function nothingWaits()                    -- the account book: is no booking of the account on its way any more?
    local _, sums = vh.ledger{pot = "bank", max = 0}
    return type(sums) == "table" and sums.waits == 0
  end
  function P.tick(now)
    if late and not deal then turnBack(now) end
    if not deal and again[1] and now >= againAt then      -- a pay-in the game took back: once a minute, through the account of the one it is for
      againAt = now + 60000
      for i, e in ipairs(again) do
        if not e.payer or (who() or e.payer) == e.payer then
          table.remove(again, i)
          vh.store.set("purse_again", again)
          if P.into(e.sum, {kind = "purse:again", account = true, text = e.text}) then owe(e.sum, e.text, e.payer) end
          break
        end
      end
    end
    local b = deal and bank()
    if not b then return end
    if deal.payer and (who() or deal.payer) ~= deal.payer then till, other = now + 15000, now return end      -- the other one is played: it goes on when the payer is back,
    if other and now - other < BACK then return end                               -- and whose.lua, which looks once a second, knows it too: else the other one gets the goods
    other = nil
    local moved = deal.into and b - deal.from or deal.from - b
    local there
    local f = fate(entry, deal.into and deal.sum or -deal.sum)      -- what the book says of this very booking
    if f == "came" then there = true               -- whatever else was booked in the same moment (the hospital's bill after a death)
    elseif f == "failed" then there, till = false, now - 1      -- the game did not take it: over at once, and for good
    else
      if strict and moved == 0 and nothingWaits() then      -- after a load: this save is from just before the booking, so it never comes
        deal.still = deal.still or now
        if now - deal.still >= 3000 then till = now - 1 end
      else deal.still = nil end
      if strict then there = moved == deal.sum else there = moved * 2 >= deal.sum end      -- something else may be booked in the same moment
      if not there and f == "waits" and now <= till + LONG then return end      -- the menu has not given it up, so nor is it given up here
    end
    if not there and now <= till then return end
    local d = deal
    deal, entry = nil, nil
    vh.store.set("deal", nil)
    if there and late then late.from = late.from + (d.into and d.sum or -d.sum) end      -- this one came: the one given up is looked for from here on
    if not there and not strict and f ~= "failed" then late = {sum = d.sum, from = d.from, into = d.into, till = now + 120000} end
    vh.log(string.format("%s: %s, %d %s", ID, d.kind, d.sum, there and "booked" or "never came"))
    over(d, there)
    if not there then untaxed(d.into and -d.sum or d.sum, d) end      -- what was told when it was asked for did not happen
    if not there and d.kind == "purse:again" then owe(d.sum, d.text, d.payer); againAt = now + 60000 end
  end
  vh.on("ledger_new", function(_, v)                -- the game took a pay-in into the wallet back
    if type(v) ~= "table" or v.mod ~= ID or v.pot ~= "cash" or v.why ~= "did not go through" then return end
    local sum = tonumber(v.sum) or 0
    for i = #ins, 1, -1 do
      local w = ins[i]
      if vh.ticks() - w.at > 60000 then table.remove(ins, i)      -- the game says so within seconds, or never
      elseif sum < 0 and -sum == w.sum then table.remove(ins, i); againAt = 0; return owe(w.sum, w.text, w.payer) end
    end
  end)
  vh.on("player_spawned", function() late = nil; strict, till = true, vh.ticks() + 15000 if deal then deal.still = nil end end)
  return P
end
