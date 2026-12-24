-- Market apps, the money. Every dollar of the four apps goes through here.
--   up to $5,000   out of the wallet, or out of the account when the wallet is short; above it always out of the account
--   the account    a booking is only asked for, and shows a moment later. So what is bought is written down first ("deal" in the
--                  store) and is yours when the account shows the sum: a crash, a death or a load in between charges nothing twice
--   your money     B.give() keeps a list ("owed") until each sum is really there; it goes through missions and restarts
--   due            what you agreed to before (a lot you won, an instalment): tried until it is paid, or its time is over

return function(vh, H)
  local B = {DONE = {}, FAIL = {}}
  local EDGE, MOST = 5000, 2000000
  local deal = vh.store.get("deal", false)       -- {kind, sum, from, into, text, ...}, one at a time
  local owed = vh.store.get("owed", {})          -- {sum, text, kind, app, wait}
  local due = vh.store.get("due", {})            -- {kind, sum, text, till, ...}
  if type(deal) ~= "table" then deal = false end
  if type(owed) ~= "table" then owed = {} end
  if type(due) ~= "table" then due = {} end
  local strict, till = true, vh.ticks() + 20000  -- after a start or a load only the exact sum counts: it may be the account of another save
  local late                                     -- a payment given up; the bank may still book it: then it goes back
  local nextGive = 0
  local money = H.money

  local function bank() return vh.has("bank") and vh.bank() or nil end
  function B.funds(sum)                          -- is there enough for it, where it would be taken from
    local b = (bank() or 0) - 1                  -- the last dollar stays in the account
    return sum <= EDGE and (vh.cash() or 0) >= sum or b >= sum
  end
  function B.busy() return deal ~= false end
  function B.owed() local s = 0 for _, o in ipairs(owed) do s = s + o.sum end return s end
  function B.why(sum) return H.closed() or deal and "One moment, the bank is busy" or sum > MOST and "The bank moves $2,000,000 at a time" or not B.funds(sum) and "Not enough money" or nil end
  local function keep() vh.store.set("deal", deal); vh.store.set("owed", owed); vh.store.set("due", due) end
  local OF = {car = "car", rate = "car", fix = "car", payoff = "car", bring = "car", lot = "car", basket = "food", pass = "food"}
  local function spent(d) if not d.free then vh.emit("expense", {from = "market", what = d.text, sum = d.sum, kind = OF[d.kind] or "shop"}) end end      -- once it is really paid

  -- WHAT: {kind, text, free, ...}: DONE[kind](what, ok) is called once, now or when the account shows it. free: no shopping, so no
  -- sales tax. Answers why not, or nil: paid or on its way.
  function B.pay(sum, what)
    sum = math.floor(sum)
    if sum < 1 then return "Nothing to pay" end
    local no = B.why(sum)
    if no then return no end
    what.sum = sum
    if sum <= EDGE and (vh.cash() or 0) >= sum then
      local ok, why = vh.cash_take(sum)
      if not ok then return tostring(why) end
      if what.free then vh.emit("untaxed", {amount = -sum, what = what.text}) end
      H.log("%s: $%d out of the wallet", what.kind, sum)
      spent(what)
      B.DONE[what.kind](what, true)
      return
    end
    if not vh.has("bank_take") then return "The account can't be reached" end
    what.from = bank()
    deal, strict, till = what, false, vh.ticks() + 45000
    keep()
    local ok, why = vh.bank_take(sum)
    H.log("%s: $%d out of the account: %s", what.kind, sum, tostring(why))
    if not ok then deal = false; keep(); return tostring(why) end
    if what.free then vh.emit("untaxed", {amount = -sum, what = what.text}) end
  end

  -- Money for the player. O: {text, free, app}; kind for Economy: "sale" when left out.
  function B.give(sum, o)
    sum = math.floor(sum)
    if sum < 1 then return end
    owed[#owed + 1] = {sum = math.min(sum, MOST), text = o.text, free = o.free, app = o.app, kind = o.kind or "sale"}
    keep()
    nextGive = math.min(nextGive, vh.ticks())
  end
  local function tellEconomy(o)
    if o.free then vh.emit("untaxed", {amount = o.sum, what = o.text}) else vh.emit("income", {from = "market", what = o.text, sum = o.sum, kind = o.kind}) end
  end
  local function given(o) vh.note{kind = "receipt", title = o.app or "Market apps", text = o.text, amount = "+ " .. money(o.sum)} end
  local function giveTick(now)
    if #owed == 0 or deal or now < nextGive then return end
    nextGive = now + 10000
    local o = owed[1]
    local small = o.sum <= EDGE
    if small then
      local ok, why = vh.cash_add(o.sum)
      if ok then table.remove(owed, 1); keep(); nextGive = now + 1500; tellEconomy(o); return given(o) end
      H.log("the wallet does not take $%d: %s", o.sum, tostring(why))      -- full: then into the account
    end
    local b = bank()
    if not b or not vh.has("bank_add") then return end
    table.remove(owed, 1)
    deal, strict, till = {kind = "give", into = true, sum = o.sum, from = b, o = o}, false, now + 45000
    keep()
    local ok, why = vh.bank_add(o.sum)
    H.log("$%d into the account: %s", o.sum, tostring(why))
    if ok then tellEconomy(o) else deal = false; table.insert(owed, 1, o); keep() end
  end
  B.DONE.give = function(d, ok)
    if ok then return given(d.o) end
    table.insert(owed, 1, d.o)                    -- not there after 45 s: once more, a little later
    nextGive = vh.ticks() + 30000
    keep()
  end

  -- What was agreed to before. O: {kind, text, till = seconds played, ...} -> DONE[kind](o, true), or FAIL[kind](o) when its time is over.
  function B.owe(sum, o) o.sum = math.floor(sum); due[#due + 1] = o; keep() end
  function B.due() return due end
  function B.forgive(test) for i = #due, 1, -1 do if test(due[i]) then table.remove(due, i) end end keep() end
  local function dueTick()
    for i, o in ipairs(due) do
      if deal then return end
      if B.why(o.sum) == nil then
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
    if late then
      local b = bank()
      if b and late.from - b == late.sum then B.give(late.sum, {text = "Booked too late, back to you", free = true}); late = nil
      elseif now > late.till then late = nil end
    end
    if not deal then return end
    local b = bank()
    if not b then return end
    local moved = deal.into and b - deal.from or deal.from - b
    local there
    if strict then there = moved == deal.sum else there = moved * 2 >= deal.sum end      -- something else may be booked in the same moment
    if not there and now <= till then return end
    local d = deal
    deal = false
    if not there and not d.into and not strict then late = {from = d.from, sum = d.sum, till = now + 120000} end
    keep()
    H.log("%s: $%d %s", d.kind, d.sum, there and "booked" or "never came")
    if not there and d.due then due[#due + 1] = d; return keep() end      -- owed as before, and tried again
    if there and not d.into then spent(d) end
    if B.DONE[d.kind] then B.DONE[d.kind](d, there) end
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
