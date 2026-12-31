-- The bank: a mortgage worked out by yourself, paying back early, a new rate, money on a home you own, a pause, and what happens step
-- by step when an instalment is missing. Part of parts/home (estate.lua keeps the loans and collects them; it loads this file and
-- shares the table A). VINCO (PolyForm Noncommercial 1.0.0), own work.
--   rate      by the score of Economy (640 without it), a little more with 10 % down or over 60 days, a little less with half down
--   arrears   1 a letter, 2 a fee of 2 %, 3 the bank offers to buy the home, 4 the last warning, 5 it is gone. What the home brought
--             over the debt is yours. A pause of three days once for each loan: interest goes on, nothing is due
--   Economy   collects by its own bills. Then late bills count: warnings after three and six noons, after eight the home is gone
return function(vh, A)
  local H, S, L = A.H, A.S, {}
  local loans = A.loan
  local lost = vh.store.get("lost_day", -1000)    -- the last time the bank took one: 0.2 % more for twenty days
  L.DOWNS, L.TERMS = {10, 20, 30, 50}, {10, 20, 30, 60}
  L.PAUSE, L.SECOND, L.FEE, L.QUICK = 3, 0.6, 0.01, 0.8      -- days; share of the worth lent in all; fee of a new rate; what the bank gives for a home
  local function score() local e = A.economy(); return e and tonumber(e.score) or 640 end
  L.score = score
  function L.rate(down, days)                     -- a day
    local r = A.rate() + (down <= 10 and 0.001 or down >= 50 and -0.001 or 0) + (days >= 60 and 0.001 or 0) + (S.day() - lost < 20 and 0.002 or 0)
    return math.max(0.003, r)
  end
  function L.first(sum, days, rate) return math.ceil(sum / days) + math.ceil(sum * rate) end      -- the first instalment, the highest
  function L.interest(sum, days, rate)            -- all of it
    local all, left = 0, sum
    for d = days, 1, -1 do all, left = all + math.ceil(left * rate), left - math.ceil(left / d) end
    return all
  end
  function L.why(h, down)                         -- why the bank says no
    return A.noLoan(h) or A.trust and down < A.trust.least() and "With your register at least " .. A.trust.least() .. " %" or down == 10 and score() < 640 and "10 % only with a score of 640" or nil
  end

  -- ---------------------------------------------------------------- a loan you have
  local function tell(why, what) if why then A.say(what .. " - " .. why) end end
  function L.extra(k, sum)                        -- back early: the days stay, the instalments get smaller
    local l, h = loans[k], A.byKey(k)
    if not l or not h then return end
    tell(A.pay(math.min(sum, l.left), {kind = "extra", k = k, text = "Mortgage, paid early: " .. A.short(h)}), "nothing paid")
  end
  function A.DONE.extra(d, ok)
    local l, h = loans[d.k], A.byKey(d.k)
    if not l or not h or d.sum > l.left + l.open then return "back" end
    if not ok then return A.say("the bank did not book the payment") end
    l.left = l.left - d.sum
    if l.left < 0 then l.open, l.left = math.max(0, l.open + l.left), 0 end
    if l.left <= 0 and l.open <= 0 then
      loans[d.k] = nil
      A.letter("your mortgage is paid off", A.w(h, A.short(h) .. ": the last instalment has arrived. The home belongs to you alone now.", A.short(h) .. ": the last instalment has arrived. It belongs to you alone now."), "my:" .. d.k)
    end
    A.save("loans", loans)
    vh.note{kind = "receipt", title = A.short(h), text = "Paid back early. The instalments are smaller now", amount = "- " .. A.money(d.sum)}
  end
  function L.fee(k) return math.max(50, math.ceil(loans[k].left * L.FEE)) end
  function L.better(k, days)                      -- the rate you would get today over so many days
    local l, h = loans[k], A.byKey(k)
    local share = h and l.left / math.max(1, A.value(h)) or 1
    return L.rate(share <= 0.5 and 50 or 20, days)
  end
  function L.refinance(k, days)
    local l, h = loans[k], A.byKey(k)
    if not l or not h then return end
    tell(A.pay(L.fee(k), {kind = "refi", k = k, days = days, rate = L.better(k, days), text = "New mortgage rate: " .. A.short(h)}), "nothing changed")
  end
  function A.DONE.refi(d, ok)
    local l, h = loans[d.k], A.byKey(d.k)
    if not l or not h then return "back" end
    if not ok then return A.say("the bank did not book the payment") end
    l.rate, l.days = d.rate, d.days
    A.save("loans", loans)
    A.letter("your new rate", string.format("%s: %s, in %d daily instalments with %.1f %% interest a day on what is left.", A.short(h), A.money(l.left), d.days, d.rate * 100), "loan:" .. d.k)
  end
  function L.room(k)                              -- what the bank would lend on it
    local h = A.byKey(k)
    if not h or A.toDo(h) or not h.id then return 0 end
    return math.max(0, math.floor((A.value(h) * L.SECOND - A.left(k)) / 100) * 100)
  end
  function L.whyNoSecond(k)
    local e, l = A.economy(), loans[k]
    if A.busy() then return A.busy() end
    if L.room(k) < 5000 then return "The bank lends 60 % of its worth, and from $5,000" end
    if e and (e.late or e.broke) then return "Not with late bills" end
    if l and (l.missed or 0) > 0 then return "First pay what is open" end
    local c = 0
    for x in pairs(loans) do if x ~= k then c = c + 1 end end
    return c >= 2 and "Two mortgages are the most" or nil
  end
  function L.second(k, sum)
    local h = A.byKey(k)
    if not h or L.whyNoSecond(k) then return end
    sum = math.min(sum, L.room(k))
    tell(A.payOut(sum, {kind = "second", k = k, rate = L.rate(20, 30) + 0.001, text = "Loan on " .. A.short(h)}), "no loan")
  end
  function A.DONE.second(d, ok)
    local h, l = A.byKey(d.k), loans[d.k]
    if not ok then return A.say("no loan - the bank did not book it") end
    if not h then return end
    if l then
      l.rate = (l.left * l.rate + d.sum * d.rate) / (l.left + d.sum)      -- one loan of both, at the average
      l.left, l.amount, l.days = l.left + d.sum, l.amount + d.sum, math.max(l.days, 30)
    else loans[d.k] = {left = d.sum, days = 30, rate = d.rate, amount = d.sum, open = 0, missed = 0} end
    A.save("loans", loans)
    A.letter("your loan", A.w(h, string.format("%s: %s are in your account. The home stands for it.", A.short(h), A.money(d.sum)), string.format("%s: %s are in your account. The property stands for it.", A.short(h), A.money(d.sum))), "loan:" .. d.k)
  end
  function L.whyNoPause(k)
    local l = loans[k]
    return not l and "No mortgage" or l.pause and "The pause is running" or l.paused and "Once for each mortgage" or (l.missed or 0) >= 4 and "Too late for that" or nil
  end
  function L.pause(k)
    if L.whyNoPause(k) then return end
    loans[k].pause, loans[k].paused = L.PAUSE, true
    A.save("loans", loans)
    A.say("three days without an instalment. The interest goes on")
  end
  function L.pausing(l)                           -- called once a day by estate.lua
    if not l.pause then return false end
    l.left = l.left + math.ceil(l.left * l.rate)
    l.pause = l.pause > 1 and l.pause - 1 or nil
    return true
  end

  -- ---------------------------------------------------------------- what is missing
  function L.step(k, h, l)                        -- what the letter adds; estate.lua has counted
    if l.missed == 1 then return not l.paused and "Short of money? Ask for a pause in the app." or "" end
    if l.missed == 2 then
      local fee = math.max(20, math.ceil(l.open * 0.02))
      l.open = l.open + fee
      return "A fee of " .. A.money(fee) .. " was added."
    end
    if l.missed == 3 then return A.w(h, "We would buy the home from you. The offer is in the app.", "We would buy it from you. The offer is in the app.") end
    return A.w(h, "This is the last warning. Tomorrow at noon the home is gone. Sell it before that, and what is over the debt is yours.", "This is the last warning. Tomorrow at noon it is gone. Sell it before that, and what is over the debt is yours.")
  end
  function L.quick(k)                             -- the bank buys it: what is left for you
    local h = A.byKey(k)
    return h and math.floor(A.value(h) * L.QUICK) - A.left(k) or 0
  end
  function L.canQuick(k) local l = loans[k]; return l ~= nil and ((l.missed or 0) >= 3 or (l.late or 0) >= 6) end
  function L.sellQuick(k)
    local h = A.byKey(k)
    if not h or not L.canQuick(k) then return end
    if H.lastSafe(h) then return A.say("empty the safe first") end
    local sum = L.quick(k)
    if sum < 1 then
      if A.sales then A.sales.done(h, {sum = 0, offer = math.floor(A.value(h) * L.QUICK), bank = A.left(k), fee = 0}) end
      H.lose(h)
      return A.say(A.short(h) .. " - sold to the bank, and the debt is gone")
    end
    tell(A.payOut(sum, {kind = "sell", k = k, text = "Home sold: " .. A.short(h), income = "sale", cost = math.min(sum, H.paid(h)), offer = math.floor(A.value(h) * L.QUICK), fee = 0, bank = A.left(k)}), "not sold")
  end
  function L.taken(h, l)                          -- just before it goes
    lost = S.day()
    A.save("lost_day", lost)
    local over = math.floor(A.value(h) * 0.7) - l.left - l.open
    if A.sales then A.sales.done(h, {sum = math.max(0, over), offer = math.floor(A.value(h) * 0.7), bank = l.left + l.open, fee = 0, taken = true}) end
    if over > 0 then A.owe(over, "What was left after the sale of " .. A.short(h)) end
  end
  function L.watched(k, h, l, late)               -- a noon with Economy: its bills are paid or late
    if not late then l.late = nil return end
    l.late = (l.late or 0) + 1
    if l.late == 3 then A.letter("your bills are late", A.w(h, A.short(h) .. ": the mortgage is among them. Pay them in the bank app. After eight days in a row the bank takes the home.", A.short(h) .. ": the mortgage is among them. Pay them in the bank app. After eight days in a row the bank takes it."), "my:" .. k)
    elseif l.late == 6 then A.letter("the last warning", A.w(h, A.short(h) .. ": pay your late bills within two days, or sell the home to the bank in the app.", A.short(h) .. ": pay your late bills within two days, or sell it to the bank in the app."), "loan:" .. k); A.say(A.short(h) .. " - two days left to pay the late bills")
    elseif l.late >= 8 then
      L.taken(h, l)
      H.taken(h)
      A.letter(A.w(h, "we took the home back", "we took it back"), 
        A.w(h, A.short(h) .. ": your bills were late for eight days. The home belongs to the bank now, and the debt is gone.", A.short(h) .. ": your bills were late for eight days. It belongs to the bank now, and the debt is gone. What stands there stays where it is."))
      A.say(A.short(h) .. " - the bank has taken it back")
    end
  end
  return L
end
