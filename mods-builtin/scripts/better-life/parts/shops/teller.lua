-- Money: the cash machine (over the game's own) and the bank counter.
--   the machine    take out and pay in between the account and the wallet, with a book of what you did there and a daily limit
--   the counter    more than the machine gives, a higher limit, and what Economy knows: loan, savings, bills
--   with Economy   "bank_ask" {from} -> "bank" {loan, limit, rate, offers, bills, savings, frozen, score};
--                  "bank_do" {id, act, of, sum} -> "bank_done" {id, ok, why}. Economy moves the money for these itself.
return function(vh, H)
  local M = {}
  local my, S, cfg, T, P = H.my, H.S, H.cfg, H.till, H.people
  local QUICK, WALLET = {20, 50, 100, 200, 500, 1000}, 20000
  local LIMITS = {{sum = 5000, name = "Standard card"}, {sum = 10000, name = "Silver card", cost = 50}, {sum = 20000, name = "Gold card", cost = 150}}
  my.book = type(my.book) == "table" and my.book or {}      -- {day, hour, what, sum}: the last bookings at a machine or a counter
  my.cardAt = H.clamp(math.floor(tonumber(my.cardAt) or 1), 1, #LIMITS)

  local function note(what, sum)
    table.insert(my.book, 1, {day = S.day(), hour = S.hour(), what = what, sum = sum})
    my.book[13] = nil
    H.save()
  end
  local function out() local d = my.out return d and d.day == S.day() and d.sum or 0 end
  function M.left() return cfg.limit and math.max(0, LIMITS[my.cardAt].sum - out()) or WALLET end
  local bank, bankAt, askedAt = {}, -1e9, -1e9     -- what Economy said last
  local function ask(now) if now - askedAt >= 4000 then askedAt = now; vh.emit("bank_ask", {from = H.ID}) end end
  vh.on("bank", function(_, v) if type(v) == "table" then bank, bankAt = v, vh.ticks() end end)
  local function known() return H.fresh(bankAt, 15000) end
  function M.again() askedAt, bankAt = -1e9, -1e9; ask(vh.ticks()) end
  M.known = known
  local function frozen() return known() and (tonumber(bank.frozen) or 0) > 0 end
  local function room() return math.max(0, WALLET - T.cash()) end

  function M.outWhy(sum, counter)
    if frozen() then return "Your account is frozen for " .. bank.frozen .. " more days" end
    if T.busy() then return "One moment, the last booking is still running" end
    if sum < 1 then return "Choose an amount" end
    if T.funds("card") < sum then return "Not enough in the account" end
    if sum > room() then return "Your wallet holds $20,000 at most" end
    if not counter and sum > M.left() then return "Over today's limit of your card. The bank counter gives more" end
  end
  function M.take(sum, counter)
    local why = M.outWhy(sum, counter)
    if why then return H.tell(why, "bad") end
    why = T.pay{sum = sum, what = "Cash withdrawal", how = "card", free = true, done = function(ok, no)
      if not ok then return H.tell(no, "bad") end
      if not counter then my.out = {day = S.day(), sum = out() + sum} end
      note(counter and "Taken out at the counter" or "Taken out", -sum)
      local had = T.cash()
      T.give(sum, {what = "Cash withdrawal", free = true, quiet = true})
      H.tell(H.money(sum) .. ", please count it")
      return {cash = had + sum}
    end}
    H.tell(why or "One moment ...", why and "bad" or nil)
  end
  function M.inWhy(sum)
    if T.busy() then return "One moment, the last booking is still running" end
    if sum < 1 then return "Choose an amount" end
    if not T.bank() or not vh.has("bank_add") then return "No line to the bank" end
    return T.cash() < sum and "You do not have that much with you" or nil
  end
  function M.put(sum)
    local why = M.inWhy(sum)
    if why then return H.tell(why, "bad") end
    why = T.pay{sum = sum, what = "Paid into the account", how = "cash", free = true, done = function()
      note("Paid in", sum)
      T.give(sum, {what = "Paid into the account", free = true, to = "bank", quiet = true})
      H.tell(H.money(sum) .. " paid in. It shows in a moment")
    end}
    if why then H.tell(why, "bad") end
  end

  -- ---------------------------------------------------------------- what Economy does
  local asked, number = {}, 0
  vh.on("bank_done", function(_, v)
    local a = type(v) == "table" and asked[v.id]
    if not a then return end
    asked[v.id] = nil
    askedAt = -1e9
    H.log("%s: %s %s", a.text, tostring(v.ok), tostring(v.why or ""))
    if v.ok then note(a.text, a.sum) H.tell(a.good) else H.tell(tostring(v.why or "The bank says no"), "bad") end
  end)
  function M.go(act, sum, of, text, good, sign)
    number = number + 1
    local id = "shops:" .. number
    asked[id] = {text = text, good = good, sum = (sign or -1) * sum}
    vh.emit("bank_do", {id = id, act = act, sum = sum, of = of, from = H.ID})
    vh.after(3000, function() if asked[id] then asked[id] = nil; H.tell("The bank does not answer. Nothing was booked", "bad") end end)
  end
  local OFF = "Needs the Economy part"
  local function days(v) return tostring(math.max(0, math.floor(tonumber(v) or 0))) end
  local function billsPage()
    local p = {title = "Bills and taxes"}
    for i, b in ipairs(known() and type(bank.bills) == "table" and bank.bills or {}) do
      if i > 30 then break end
      local sum = math.floor(tonumber(b.left) or 0)
      p[#p + 1] = {kind = "button", text = tostring(b.what), sub = tostring(b.from), right = H.money(sum), tone = b.late and "bad" or nil, why = T.funds("card") < sum and "Not enough in the account" or nil,
        confirm = "Pay " .. H.money(sum) .. " to " .. tostring(b.from) .. "?", on = function() M.go("pay", sum, b.id, tostring(b.from), "Paid. The receipt is in your bank app") end}
    end
    if #p == 0 then p[1] = {kind = "text", text = known() and "Nothing is open. Well done." or OFF .. "."} end
    return p
  end
  local function loanPage()
    local p = {title = "Loan"}
    if not known() then p[1] = {kind = "text", text = OFF .. "."} return p end
    local l = type(bank.loan) == "table" and bank.loan or nil
    local left = l and math.floor(tonumber(l.left) or 0) or 0
    if left > 0 then
      p[#p + 1] = {kind = "head", text = "Still to pay back", right = H.money(left), sub = days(l.days) .. " days left"}
      p[#p + 1] = {kind = "button", text = "Pay all of it back", right = H.money(left), sub = "In cash", why = T.funds("cash") < left and "Bring it in cash: there is not enough in your wallet" or nil, confirm = "Pay back " .. H.money(left) .. "?",
        on = function() M.go("repay", left, nil, "Loan paid back", "That is settled. Good for your name") end}
      return p
    end
    local rate = tonumber(bank.rate)
    p[#p + 1] = {kind = "text", text = "What the bank lends you depends on your score." .. (rate and string.format(" Today %.1f %% interest.", rate * 100) or "")}
    for _, sum in ipairs(type(bank.offers) == "table" and bank.offers or {}) do
      sum = math.floor(tonumber(sum) or 0)
      if sum > 0 then
        p[#p + 1] = {kind = "button", text = "Borrow " .. H.money(sum), why = sum > (tonumber(bank.limit) or 0) and "Your score is too low for that. Pay your bills on time, and it rises" or nil,
          confirm = "Borrow " .. H.money(sum) .. "?", on = function() M.go("borrow", sum, nil, "Loan", "Sign here, and here. The money is yours", 1) end}
      end
    end
    return p
  end
  local function savePage(v)
    local p = {title = "Savings"}
    if not known() or type(bank.savings) ~= "table" then p[1] = {kind = "text", text = OFF .. "."} return p end
    v.sum = v.sum or 100
    p[1] = {kind = "head", text = "Savings account", right = H.money(tonumber(bank.savings.sum) or 0), sub = "A little interest every day"}
    p[2] = M.step(v)
    p[3] = {kind = "button", text = "Put " .. H.money(v.sum) .. " aside", why = T.funds("card") < v.sum and "Not enough in the account" or nil, on = function() M.go("save", v.sum, bank.savings.id, "Into savings", "Good idea. Put aside") end}
    p[4] = {kind = "button", text = "Take " .. H.money(v.sum) .. " back", why = (tonumber(bank.savings.sum) or 0) < v.sum and "There is not that much in it" or nil,
      on = function() M.go("unsave", v.sum, bank.savings.id, "Out of savings", "It is in your account in a moment", 1) end}
    return p
  end

  -- ---------------------------------------------------------------- the pages
  local STEPS = {10, 100, 1000}
  function M.step(v)                               -- any amount, in steps you choose
    v.sum, v.by = v.sum or 100, v.by or 2
    return {kind = "step", text = "Amount", right = H.money(v.sum), sub = "Steps of " .. H.money(STEPS[v.by]), on = function(d) v.sum = H.clamp(v.sum + (d or 1) * STEPS[v.by], 10, 20000); H.refresh() end}
  end
  local function size(v) return {text = "Change the steps", right = H.money(STEPS[v.by or 2]), on = function() v.by = (v.by or 2) % #STEPS + 1; H.refresh() end} end
  local function bookPage()
    local p = {title = "Last bookings"}
    for _, b in ipairs(my.book) do
      local ago = S.day() - (tonumber(b.day) or 0)
      p[#p + 1] = {text = tostring(b.what), sub = ago <= 0 and "Today, " .. tostring(b.hour) .. ":00" or ago == 1 and "Yesterday" or ago .. " days ago", right = H.money(tonumber(b.sum) or 0), tone = (tonumber(b.sum) or 0) > 0 and "good" or nil}
    end
    if #p == 0 then p[1] = {kind = "text", text = "Nothing yet."} end
    return p
  end
  local function transfers(p)
    p[#p + 1] = {text = "Bills and taxes", sub = known() and #(type(bank.bills) == "table" and bank.bills or {}) .. " open" or OFF, open = "bills", why = not known() and OFF or nil}
    p[#p + 1] = {text = "Loan", open = "loan", why = not known() and OFF or nil}
  end
  local atm, desk = H.BY.atm, H.BY.bank
  atm.staff = false
  local function sub(v, path)
    if path == "book" then return bookPage() elseif path == "bills" then return billsPage() elseif path == "loan" then return loanPage() elseif path == "save" then return savePage(v) end
  end
  function atm.view(v, path)
    ask(vh.ticks())
    local other = sub(v, path)
    if other then return other end
    if path == "in" then
      local p = {title = "Pay in", {kind = "head", text = "In your wallet", right = H.money(T.cash())}}
      for _, q in ipairs(QUICK) do p[#p + 1] = {kind = "button", text = H.money(q), why = M.inWhy(q), on = function() M.put(q) end} end
      p[#p + 1] = {kind = "button", text = "All of it", right = H.money(T.cash()), why = M.inWhy(math.min(WALLET, T.cash())), on = function() M.put(math.min(WALLET, T.cash())) end}
      p[#p + 1] = M.step(v)
      p[#p + 1] = size(v)
      p[#p + 1] = {kind = "button", text = "Pay in " .. H.money(v.sum), why = M.inWhy(v.sum), on = function() M.put(v.sum) end}
      return p
    end
    if path == "out" then
      local p = {title = "Take out", {kind = "head", text = "In your account", right = H.money(T.bank() or 0), sub = cfg.limit and "Your card gives " .. H.money(M.left()) .. " more today" or nil}}
      for _, q in ipairs(QUICK) do p[#p + 1] = {kind = "button", text = H.money(q), why = M.outWhy(q), on = function() M.take(q) end} end
      p[#p + 1] = M.step(v)
      p[#p + 1] = size(v)
      p[#p + 1] = {kind = "button", text = "Take out " .. H.money(v.sum), why = M.outWhy(v.sum), on = function() M.take(v.sum) end}
      return p
    end
    local p = {title = "Cash machine", {kind = "head", text = "Your account", right = T.bank() and H.money(T.bank()) or "no line"}, {text = "In your wallet", right = H.money(T.cash()), sub = "It holds $20,000 at most"}}
    p[#p + 1] = {text = "Take out", open = "out"}
    p[#p + 1] = {text = "Pay in", open = "in"}
    p[#p + 1] = {text = "Last bookings", open = "book"}
    p[#p + 1] = {kind = "section", text = "Transfers"}
    transfers(p)
    return p
  end
  function desk.view(v, path)
    ask(vh.ticks())
    local other = sub(v, path)
    if other then return other end
    if path == "cash" then
      return {title = "Cash at the counter", {kind = "head", text = "Your account", right = H.money(T.bank() or 0), sub = "Wallet " .. H.money(T.cash())}, M.step(v), size(v),
        {kind = "button", text = "Take out " .. H.money(v.sum), why = M.outWhy(v.sum, true), on = function() M.take(v.sum, true) end},
        {kind = "button", text = "Pay in " .. H.money(v.sum), why = M.inWhy(v.sum), on = function() M.put(v.sum) end}}
    end
    if path == "card" then
      local p = {title = "Your card", {kind = "head", text = LIMITS[my.cardAt].name, right = H.money(LIMITS[my.cardAt].sum), sub = "A day at the machine"}}
      for i, l in ipairs(LIMITS) do
        if i > my.cardAt then
          p[#p + 1] = {kind = "button", text = l.name, sub = H.money(l.sum) .. " a day", right = H.money(l.cost), why = frozen() and "Not while your account is frozen" or T.why(l.cost, v.how), on = function()
            local why = T.pay{sum = l.cost, what = l.name, how = v.how, done = function(ok, no)
              if not ok then return H.tell(no, "bad") end
              my.cardAt = i
              H.save()
              H.tell("Here is your new card. The old one is cut up")
            end}
            if why then H.tell(why, "bad") end
          end}
        end
      end
      if #p == 1 then p[2] = {kind = "text", text = "There is no better one."} end
      return p
    end
    local loan = v.place.loan
    local p = {title = v.place.name, {kind = "head", text = loan and "Quick money, few questions" or "What can we do for you?", right = T.bank() and H.money(T.bank()) or nil}}
    p[#p + 1] = {text = "Loan", sub = known() and "" or OFF, open = "loan", why = not known() and OFF or nil}
    if not loan then
      p[#p + 1] = {text = "Savings", sub = known() and "" or OFF, open = "save", why = not known() and OFF or nil}
      p[#p + 1] = {text = "Cash at the counter", sub = "Without the limit of the machine", open = "cash"}
      p[#p + 1] = {text = "Your card", sub = LIMITS[my.cardAt].name, open = "card"}
      p[#p + 1] = {text = "Last bookings", open = "book"}
    end
    p[#p + 1] = {text = "Bills and taxes", open = "bills", why = not known() and OFF or nil}
    p[#p + 1] = P.talkRow(v)
    return p
  end
  return M
end
