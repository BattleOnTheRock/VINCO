-- Sums a wallet can't hold. Out: from the wallet when it is enough there, else from the account. In: up to $5,000 into the wallet, more
-- into the account. A booking of the account is only asked for; what it was for happens when the account shows it. It is written
-- down ("deal"), so a crash or a death loses nothing. The same file lies in Small businesses and Car trade.
--   local P = load(vh.read_file("purse.lua"), "=purse")()(vh, "business", DONE)
--   P.pay(sum, what), P.into(sum, what): nil when it is done or on its way, else why not. what = {kind = "...", untaxed = true, ...}
--   DONE[what.kind](what, ok) once, when it is there, or never came; P.tick(now) once a second; P.busy()
return function(vh, ID, DONE)
  local P = {}
  local deal = vh.store.get("deal", nil)
  deal = type(deal) == "table" and type(deal.kind) == "string" and tonumber(deal.sum) and tonumber(deal.from) and deal or nil
  local strict, till = deal ~= nil, vh.ticks() + 15000      -- strict: after a load only the exact sum counts, the account may be another save's
  local function bank() return vh.has("bank") and vh.bank() or nil end
  local function over(what, ok) if DONE[what.kind] then DONE[what.kind](what, ok) end end
  local function booked(sum, what, into, before)
    what.sum, what.from, what.into = sum, before, into
    deal, strict, till = what, false, vh.ticks() + 15000
    vh.store.set("deal", deal)
  end
  local function untaxed(sum, what) if what.untaxed then vh.emit("untaxed", {amount = sum, what = what.text or ID}) end end
  function P.busy() return deal ~= nil end
  function P.pay(sum, what)
    sum = math.floor(sum)
    if deal then return "Your last payment is still on its way" end
    if sum < 1 then return over(what, true) end
    if what.wallet or sum <= 20000 and (vh.cash() or 0) >= sum then      -- wallet: only from there
      local ok, why = vh.cash_take(sum)
      if not ok then return tostring(why) end
      untaxed(-sum, what)
      return over(what, true)
    end
    local b = bank()
    if not b or not vh.has("bank_take") then return "Not enough in your wallet" end
    if b <= sum then return "Not enough money: neither in the wallet nor in the account" end
    if sum > 2000000 then return "The bank moves $2,000,000 at a time" end
    local ok, why = vh.bank_take(sum)
    vh.log(string.format("%s: %s, %d from the account: %s", ID, what.kind, sum, tostring(why)))
    if not ok then return tostring(why) end
    booked(sum, what, false, b)
    untaxed(-sum, what)
  end
  function P.into(sum, what)
    sum = math.floor(math.min(2000000, sum))
    if deal then return "Your last payment is still on its way" end
    if sum < 1 then return over(what, true) end
    if sum <= 5000 and not what.account then
      local ok, why = vh.cash_add(sum)
      if not ok then return tostring(why) end
      untaxed(sum, what)
      return over(what, true)
    end
    local b = bank()
    if not b or not vh.has("bank_add") then return "The account can't be reached" end
    local ok, why = vh.bank_add(sum)
    vh.log(string.format("%s: %s, %d into the account: %s", ID, what.kind, sum, tostring(why)))
    if not ok then return tostring(why) end
    booked(sum, what, true, b)
    untaxed(sum, what)
  end
  function P.tick(now)
    local b = deal and bank()
    if not b then return end
    local moved = deal.into and b - deal.from or deal.from - b
    local there
    if strict then there = moved == deal.sum else there = moved * 2 >= deal.sum end      -- something else may be booked in the same moment
    if not there and now <= till then return end
    local d = deal
    deal = nil
    vh.store.set("deal", nil)
    vh.log(string.format("%s: %s, %d %s", ID, d.kind, d.sum, there and "booked" or "never came"))
    over(d, there)
  end
  vh.on("player_spawned", function() strict, till = true, vh.ticks() + 15000 end)
  return P
end
