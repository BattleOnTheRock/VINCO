-- Economy, fifth file: your good name and what hangs on it. Loaded by more.lua, which gives it E and M as taxes.lua gets them, and X.
--   the score        each change is written down with its reason, the page shows the last eight
--   a purpose        a loan for a car or for a business is larger and longer, and paid into the account. Whoever has bought nothing for
--                    it after three accountings pays twice the interest ("car_bought", "expense" of kind invest)
--   for a home       what the mortgage of Leonida Homes (part home) leaves open, or all of it. Both together may take two fifths of what
--                    you earn in a day; that one is known by its bills. Whoever is behind with it gets none here
--   instalments      all open bills in three, five or ten parts, agreed on in a talk; a part that stays open ends it
--   in steps         what is never paid: a letter, a third of each wage, the savings, at last a car of yours from the app Forecourt
--                    ("seize_ask" / "seized"). Never your home, and it stops with the last late bill
--   the way through  a plan of ten accountings with a trustee: two fifths of what you earn above a free sum, then the rest is forgiven
--   cover            liability, a lawyer, loss of work, your business: a premium a week, and each pays for one kind of thing
--   a new car        "car_bought": the office wants to see it registered, on the phone or at its counter

return function(vh, S, E, M, X)
  local C = {}
  local money = E.money
  local function whole(v) return math.floor(tonumber(v) or 0) end
  local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
  local function log(...) vh.log("economy: " .. string.format(...)) end
  local function add(p, i) p[#p + 1] = i end
  local PARTS = {3, 5, 10}
  local PLAN_DAYS, FREE = 10, 500                -- accountings; dollars of a day's income that stay yours
  local STEPS = {5, 7, 10, 13}                   -- how old the oldest bill is: letter, wages, savings, car
  local PURPOSE = {
    car = {name = "Car loan", sums = {10000, 25000, 50000}, days = 20, off = 0.005, need = "buy a car"},
    business = {name = "Business loan", sums = {15000, 40000, 80000}, days = 25, off = 0.003, need = "put money into a business"},
    home = {name = "Loan for a home", sums = {10000, 30000, 60000}, days = 30, off = 0.006, need = "buy a home"},
  }
  local COVER = {                                -- premium a week at the price level 100 %
    {id = "liability", name = "Liability insurance", price = 15, sub = "Damage you do to others, all but $250"},
    {id = "legal", name = "Legal insurance", price = 20, sub = "Four fifths of what a lawyer costs"},
    {id = "work", name = "Loss of work", price = 25, sub = "Hurt: 60 % of a day's pay, 3 days"},
    {id = "business", name = "Business insurance", price = 60, sub = "Broken windows and water, 70 %"},
  }
  C.PURPOSE, C.COVER = PURPOSE, COVER

  function C.fresh(my, s)
    my.marks = {}
    for i, v in ipairs(type(s.marks) == "table" and s.marks or {}) do if i <= 8 and type(v) == "table" then my.marks[i] = {day = whole(v.day), by = whole(v.by), why = tostring(v.why)} end end
    my.cover = {}
    for _, c in ipairs(COVER) do my.cover[c.id] = type(s.cover) == "table" and s.cover[c.id] == true or nil end
    my.sick, my.sickPaid = s.sick == true or nil, clamp(whole(s.sickPaid), 0, 3)
    local r = type(s.rates) == "table" and whole(s.rates.left) > 0 and s.rates or nil
    my.rates = r and {left = whole(r.left), days = math.max(1, whole(r.days)), of = math.max(1, whole(r.of)), offences = {}} or nil
    for i, id in ipairs(r and type(r.offences) == "table" and r.offences or {}) do if i <= 20 then my.rates.offences[i] = tostring(id) end end
    -- fines: offence -> {left, paid}: what of that fine went into the instalments, and what was paid on it before. A store from before 1.1 has none.
    for id, f in pairs(r and type(r.fines) == "table" and r.fines or {}) do
      if type(id) == "string" and type(f) == "table" then my.rates.fines = my.rates.fines or {}; my.rates.fines[id] = {left = whole(f.left), paid = whole(f.paid)} end
    end
    my.agreed = tonumber(s.agreed) and whole(s.agreed) or -99
    my.force = clamp(whole(s.force), 0, 4)
    my.garnish = math.max(0, whole(s.garnish))
    local p = type(s.plan) == "table" and whole(s.plan.left) > 0 and s.plan or nil
    my.plan = p and {left = whole(p.left), debt = whole(p.debt), paid = whole(p.paid)} or nil
    if my.loan and type(s.loan) == "table" and PURPOSE[s.loan.kind] then my.loan.kind, my.loan.proof, my.loan.age = s.loan.kind, s.loan.proof == true or nil, whole(s.loan.age) end
    my.mortgages = {}
    for k, m in pairs(type(s.mortgages) == "table" and s.mortgages or {}) do if type(k) == "string" and type(m) == "table" and whole(m.sum) > 0 then my.mortgages[k] = {sum = whole(m.sum), day = whole(m.day)} end end
    my.unreg = {}
    for i, c in ipairs(type(s.unreg) == "table" and s.unreg or {}) do if i <= 5 and type(c) == "table" and type(c.key) == "string" then my.unreg[#my.unreg + 1] = {key = c.key, name = tostring(c.name)} end end
  end

  -- ---------------------------------------------------------------- the score
  function C.mark(by, why)
    local my = E.my()
    if by == 0 or not why then return end
    local first = my.marks[1]
    if first and first.why == why and first.day == my.days then first.by = first.by + by return end
    table.insert(my.marks, 1, {day = my.days, by = by, why = why})
    my.marks[9] = nil
  end
  function C.scorePage()
    local my, p = E.my(), {title = "Why this score"}
    add(p, {kind = "bar", text = "Credit score", right = tostring(my.score), value = (my.score - 300) / 550, tone = my.score >= 640 and "good" or my.score >= 500 and "warn" or "bad"})
    for _, m in ipairs(my.marks) do add(p, {text = m.why, sub = "Day " .. m.day, right = (m.by > 0 and "+ " or "- ") .. math.abs(m.by), tone = m.by > 0 and "good" or "bad"}) end
    if #my.marks == 0 then add(p, {kind = "text", text = "Nothing has changed it yet."}) end
    add(p, {kind = "text", tone = "quiet", text = "A day without a late bill: + 3. A bill paid in time: + 2. Late: - 15, and - 4 for each day more. From 640 a loan is cheaper, from 740 cheaper still."})
    return p
  end

  -- ---------------------------------------------------------------- a loan with a purpose
  local shops                                    -- what Small businesses says you have: {worth = of the registered ones, off = one that is not, at}
  vh.on("business_state", function(_, v)
    if type(v) ~= "table" or type(v.list) ~= "table" then return end
    shops = {worth = 0, off = nil, at = vh.ticks()}
    for _, s in ipairs(v.list) do
      if type(s) == "table" then
        if s.registered == true then shops.worth = shops.worth + math.max(0, whole(s.worth)) else shops.off = shops.off or tostring(s.name or "A shop"):sub(1, 40) end
      end
    end
  end)
  function C.security() return shops and vh.ticks() - shops.at < 60000 and shops or nil end
  function C.whyLoan(kind, sum)
    local my, k = E.my(), PURPOSE[kind]
    local own = kind == "business" and C.security() or nil
    if my.loan then return "You still have a loan" end
    if my.frozen > 0 then return "Not while the account is frozen" end
    if my.broke > 0 or my.plan then return "Not after a bankruptcy" end
    if M.warrant() then return "Not while the police are looking for you" end
    for _, b in ipairs(my.bills) do if b.age >= 2 then return "Not with late bills" end end
    local need = sum == k.sums[1] and 620 or sum == k.sums[2] and 680 or 740
    if my.score < need then return "For that much the score has to be " .. need end
    if own and own.off then return "Register " .. own.off .. " first, at the town hall" end
    if own and own.worth >= sum then return end      -- your shops stand for it
    local daily = sum / k.days + sum * C.rate(kind) + C.mortgage()
    if (kind == "home" or C.mortgage() > 0) and daily > M.known() / 7 * 0.4 then
      return "With your mortgage that is " .. money(daily) .. " a day. Earn " .. money(daily / 0.4) .. " a day for it, now " .. money(M.known() / 7)
    end
    if M.known() < sum / 10 then return "Earn " .. money(sum / 10) .. " in seven days first, " .. money(M.known()) .. " so far" end
  end
  -- The mortgage belongs to the part home. What it takes a day is known by the bills it sends: those of the last two days count.
  vh.on("bill", function(_, v)
    local my = E.my()
    local name = my and type(v) == "table" and v.from == "Leonida Homes" and tostring(v.what):match("^mortgage: (.+)")
    local sum = name and whole(v.amount) or 0
    if sum < 1 then return end
    my.mortgages[name:sub(1, 40)] = {sum = sum, day = my.days}
    E.save()
  end)
  -- A fine was taken back by the court or with the ticket: what is open of it falls away, and what was paid on it comes back.
  local function giveBack(sum)
    if sum < 1 then return end
    if sum <= 5000 and vh.cash_add(sum, "A fine was taken back") then E.mine(sum)      -- into the wallet: our own booking, neither income nor spending
    else E.my().held = whole(E.my().held) + sum end      -- too much for a wallet, or it is full: the bank pays it into the account as it pays back what it held, and that is no income either
  end
  vh.on("bill_drop", function(_, v)
    local my, id = E.my(), type(v) == "table" and v.offence and tostring(v.offence)
    if not my or not id then return end
    local r = my.rates
    for i = #(r and r.offences or {}), 1, -1 do
      if r.offences[i] == id then                -- it runs in instalments
        table.remove(r.offences, i)
        local f = r.fines and r.fines[id]          -- nil: agreed before 1.1, when only the number was kept: the whole fine comes off
        if f then r.fines[id] = nil end
        r.left = r.left - math.min(r.left, f and f.left or math.max(0, whole(v.amount)))
        if r.left < 1 then my.rates = nil end
        E.book("a fine was taken back, your instalments are smaller")
        if f then giveBack(f.paid) end             -- what was paid on it before the instalments comes back, as with a bill
      end
    end
    for i = #my.bills, 1, -1 do
      local b = my.bills[i]
      for j = #(b.offences or {}), 1, -1 do        -- in the rest of a plan that was broken off
        if b.offences[j] == id then
          table.remove(b.offences, j)
          b.left = b.left - math.min(b.left, math.max(0, whole(v.amount)))
          E.book("a fine was taken back, your bill is smaller")
          if b.left < 1 then table.remove(my.bills, i) end
        end
      end
      if b.offence == id then
        table.remove(my.bills, i)
        E.book(b.from .. ", " .. b.what .. ": taken back, " .. money(b.left) .. " fall away")
        giveBack(whole(b.paid))
      end
    end
    E.save()
    E.say()
  end)
  function C.mortgage()                          -- dollars a day, of all homes
    local my, sum = E.my(), 0
    for name, m in pairs(my.mortgages) do if my.days - m.day > 2 then my.mortgages[name] = nil else sum = sum + m.sum end end
    return sum
  end
  function C.rate(kind) return math.max(0.005, E.rateNow() - PURPOSE[kind].off) end
  E.ARRIVED.loan = function(w, got)
    local my, k = E.my(), PURPOSE[w.id]
    if got < 1 or not k then return vh.notify("Bank: the loan could not be paid out") end
    my.loan = {left = got, rate = tonumber(w.rate) or 0.02, days = k.days, amount = got, kind = w.id, age = 0}
    E.contract("loan", "Bank", "your loan agreement", string.format("%s: %s for %d days at %.1f %% a day. Within three days we want to see what it was for.", k.name, money(got), k.days, my.loan.rate * 100))
    E.book(k.name .. ": " .. money(got) .. " paid into the account")
    vh.notify("Bank: " .. money(got) .. " are in your account. Now " .. k.need)
  end
  function C.borrow(kind, sum)
    local why = C.whyLoan(kind, sum) or E.transfer(false, sum, {kind = "loan", id = kind, rate = C.rate(kind)})
    if why then vh.notify("Bank: no loan. " .. why) end
    return why
  end
  E.ARRIVED.repay = function(_, got, amount)
    local my = E.my()
    if got < 1 then return vh.notify("Bank: the transfer did not go through") end
    if not my.loan then my.held = my.held + got return end
    my.loan.left = my.loan.left - got
    if my.loan.left > 0 then return vh.notify("Bank: " .. money(got) .. " of your loan are paid back") end
    if my.loan.left < 0 then my.held = my.held - my.loan.left end      -- an instalment was booked meanwhile
    my.loan = nil
    E.rate(10, "a loan paid back early")
    E.book("loan paid back, " .. money(amount))
    vh.notify("Bank: your loan is paid back")
  end
  local function proof(kind)
    local my = E.my()
    local l = my and my.loan
    if not l or l.kind ~= kind or l.proof then return end
    l.proof = true
    E.rate(5, "a loan used for what it was meant for")
    vh.notify("Bank: we have seen what the loan was for. Thank you")
    E.save()
  end
  function C.loanRows(p)                         -- under the plain loan of the app Bank
    local my = E.my()
    local l = my.loan
    if l then
      if l.kind then add(p, {kind = "text", tone = l.proof and "good" or "warn", text = l.proof and "It was used for what it was meant for." or (l.age or 0) >= 3 and "You have not shown what it was for, so the interest is doubled." or "Now " .. PURPOSE[l.kind].need .. ". Without that the interest doubles after three days."}) end
      return add(p, {kind = "button", text = "Pay it back from the account", confirm = "Pay back " .. money(l.left) .. " from your account?", why = my.frozen > 0 and "The account is frozen" or (vh.has("bank") and vh.bank() or 0) <= l.left and "Not enough in the account" or nil,
        on = function() local why = E.fromAccount(l.left, {kind = "repay"}); vh.notify(why and "Bank: " .. why or "Bank: it is on its way") end})
    end
    add(p, {kind = "section", text = "For something certain"})
    add(p, {text = "Car loan", sub = "Up to $50,000 over 20 days", open = "purpose:car"})
    add(p, {text = "Business loan", sub = "Up to $80,000 over 25 days", open = "purpose:business"})
    add(p, {text = "Loan for a home", sub = "Up to $60,000 over 30 days, in testing", open = "purpose:home"})
    if C.mortgage() > 0 then add(p, {text = "Mortgage at Leonida Homes", right = money(C.mortgage()) .. " a day", tone = "quiet"}) end
  end
  function C.purposePage(kind)
    local k = PURPOSE[kind]
    if not k then return end
    local p = {title = k.name, {kind = "text", text = string.format("%d instalments, one a day, at %.1f %% a day. It is paid into your account, and within three days you %s with it.", k.days, C.rate(kind) * 100, k.need)}}
    local own = kind == "business" and C.security() or nil
    if own and own.worth > 0 then add(p, {text = "Your registered shops stand for it", right = money(own.worth), tone = "good"}) end
    for _, sum in ipairs(k.sums) do
      add(p, {kind = "button", text = "Borrow " .. money(sum), right = money(sum / k.days) .. " a day", why = C.whyLoan(kind, sum), confirm = "Borrow " .. money(sum) .. "? About " .. money(sum / k.days + sum * C.rate(kind)) .. " are due on the first day.", on = function() C.borrow(kind, sum) end})
    end
    return p
  end

  -- ---------------------------------------------------------------- instalments
  local talking = false
  function C.whyParts()
    local my = E.my()
    if my.rates then return "Instalments run already" end
    if my.plan then return "The trustee looks after your debts" end
    if E.owe() < 200 then return "Only from $200 of open bills" end
    if my.days - my.agreed < 7 then return "Once a week at most" end
    if E.busy() then return "A payment is on its way" end
  end
  local function each(sum, days) return math.ceil(sum * (1 + 0.01 * days) / days) end
  C.each = each
  function C.parts(days)
    if C.whyParts() then return false end
    local my, sum = E.my(), E.owe()
    my.rates = {left = each(sum, days) * days, days = days, of = days, offences = {}, fines = {}}
    for _, b in ipairs(my.bills) do
      if b.offence then table.insert(my.rates.offences, b.offence); my.rates.fines[tostring(b.offence)] = {left = whole(b.left), paid = whole(b.paid)} end
    end
    my.bills, my.agreed, my.force, my.garnish = {}, my.days, 0, 0
    vh.emit("office_case_drop", {from = "economy", id = "parts"})
    E.book("instalments agreed: " .. money(sum) .. " in " .. days .. " parts")
    E.mail("Leonida tax office: your instalments", money(each(sum, days)) .. " a day, " .. days .. " times, for everything that was open. If a part stays open for three days, the whole rest is due at once.", "bank", "bills")
    E.save() E.say()
    return true
  end
  function C.partsTalk(who, ped, over)
    local my, why = E.my(), C.whyParts()
    if why or talking then if why then vh.notify("Bank: " .. why) end return false end
    local sum = E.owe()
    talking = true
    local options = {}
    for i, d in ipairs(PARTS) do options[i] = {id = tostring(d), text = "In " .. d .. " parts", right = money(each(sum, d)) .. " a day", why = d == 10 and my.score < 480 and "Your score is too low for that long" or nil} end
    options[4] = {id = "no", text = "I'd rather pay it at once"}
    local id = vh.talk{ped = ped, name = who, seconds = 60, text = "You owe " .. money(sum) .. " in all. What can you spare in a day?", options = options, on_answer = function(answer)
      talking = false
      local days = tonumber(answer)
      local ok = days and E.my() == my and C.parts(math.tointeger(days))
      if over then over(ok and "Good. The first part comes with the next accounting." or "As you like. It does not get less.", ok == true) end
    end}
    if not id then talking = false end
    return id ~= nil
  end
  local function partsDay()
    local my = E.my()
    local r = my.rates
    if not r then return end
    for i, b in ipairs(my.bills) do
      if b.from == "Instalments" and b.age >= 3 then
        table.remove(my.bills, i)
        my.rates = nil
        E.rate(-25, "instalments broken off")
        E.bill("Instalments", "the whole rest, at once", r.left + b.left)
        local rest = my.bills[#my.bills]           -- a full list joins it with the newest bill that is no fine
        for k = #my.bills, 1, -1 do if not my.bills[k].offence then rest = my.bills[k] break end end
        if rest and #r.offences > 0 then            -- paid at last, the fines in it are off the record, as they would have been with the last part
          rest.offences = rest.offences or {}
          for _, id in ipairs(r.offences) do table.insert(rest.offences, id) end
        end
        return E.mail("Leonida tax office: your instalments have ended", "A part stayed open for three days. The rest is due at once now.", "bank", "bills")
      end
    end
    local part = math.min(r.left, math.ceil(r.left / r.days))
    r.left, r.days = r.left - part, math.max(1, r.days - 1)
    E.bill("Instalments", string.format("part %d of %d", r.of - r.days + (r.left < 1 and 1 or 0), r.of), part)
    if r.left < 1 then
      my.rates = nil
      for _, id in ipairs(r.offences) do vh.emit("record_set", {id = id, state = "paid"}) end
      E.rate(8, "instalments kept to the end")
    end
  end

  -- ---------------------------------------------------------------- in steps
  local seizeNo, seizing, garnishAt = 0, nil, 0
  local function late() for _, b in ipairs(E.my().bills) do if b.age >= 2 then return true end end return false end
  local function oldest() local a = 0 for _, b in ipairs(E.my().bills) do a = math.max(a, b.age) end return a end
  vh.on("income", function(_, v)
    local my = E.my()
    local sum = my and my.force >= 2 and E.cfg.force and type(v) == "table" and v.kind == "wage" and math.tointeger(tonumber(v.sum))
    if not sum or sum < 3 or sum > 2000000 then return end
    my.garnish, garnishAt = my.garnish + sum // 3, vh.ticks() + 4000
  end)
  local function garnish(now)
    local my = E.my()
    if my.garnish < 1 or now < garnishAt or E.busy() then return end
    local sum = math.min(my.garnish, E.owe(), math.max(0, (vh.cash() or 0) - 50), 20000)
    my.garnish = 0
    if sum < 1 or not vh.cash_take(sum, "A part of your wages for open bills") then return end
    E.mine(-sum)
    E.payOff(sum)
    E.book("taken from your wages for open bills: " .. money(sum))
    vh.notify("Enforcement office: " .. money(sum) .. " of your wage go to your bills")
    E.save() E.say()
  end
  local function steps()
    local my = E.my()
    if not late() then
      if my.force > 0 then
        my.force, my.garnish = 0, 0
        E.mail("Enforcement office: closed", "Nothing is late any more. We take nothing more from you.", "bank")
      end
      return
    end
    if not E.cfg.force or my.rates or my.plan or vh.has("mission") and vh.mission() == true or my.force >= 4 or oldest() < STEPS[my.force + 1] then return end
    my.force = my.force + 1
    local all = E.owe()
    log("enforcement: step %d, %d open", my.force, all)
    if my.force == 1 then
      E.mail("Enforcement office: a last word", "You owe " .. money(all) .. ". If it stays late, we take a third of each wage, then your savings, at last a car. Your home stays yours. Pay, or ask for instalments: then we stop at once.", "bank", "debts")
      vh.notify("Enforcement office: pay or ask for instalments, else we take a part of your wages")
    elseif my.force == 2 then
      E.mail("Enforcement office: your wages", "From today a third of each wage goes to your bills, until nothing is late.", "bank", "debts")
    elseif my.force == 3 then
      local sum = 0
      for _, f in ipairs({"savings", "fund", "shares"}) do
        local part = math.min(all - sum, math.floor(my.put[f] or 0))
        my.put[f], sum = my.put[f] - part, sum + part
      end
      if sum < 1 then return end
      E.payOff(sum)
      E.book("taken from your savings for open bills: " .. money(sum))
      E.mail("Enforcement office: your savings", money(sum) .. " of your savings have gone to your bills." .. (E.owe() > 0 and " " .. money(E.owe()) .. " are still open." or " Nothing is open any more."), "bank", "debts")
    else
      seizeNo = seizeNo + 1
      seizing = {id = "economy:" .. S.minute() .. "." .. seizeNo, my = my}
      vh.emit("seize_ask", {id = seizing.id, from = "economy", sum = all})
    end
  end
  vh.on("seized", function(_, v)                 -- a car went to the dealer for it: what is over comes back to you
    local my = E.my()
    if not my or not seizing or type(v) ~= "table" or v.id ~= seizing.id or seizing.my ~= my then return end
    seizing = nil
    local sum = math.min(whole(v.sum), 2000000)
    if sum < 1 then return end
    local part = math.min(sum, E.owe())
    E.payOff(part)
    my.held = my.held + sum - part
    E.book("a car seized: " .. tostring(v.name) .. ", " .. money(sum))
    E.mail("Enforcement office: your car", "We have sold " .. tostring(v.name):sub(1, 60) .. " for " .. money(sum) .. "." .. (sum > part and " What was too much is on its way to your account." or ""), "bank", "debts")
    vh.notify("Enforcement office: " .. tostring(v.name):sub(1, 60) .. " was seized and sold")
    E.save() E.say()
  end)

  -- ---------------------------------------------------------------- the way through a bankruptcy
  function C.whyPlan()
    local my = E.my()
    if my.plan then return "A plan runs already" end
    if my.sent then return "Wait until your transfer has arrived" end
    if my.broke > 0 then return "Not so soon after the last one" end
    if C.debts() < 2000 then return "Only from $2,000 of debt" end
    if E.invested() >= C.debts() then return "You can pay it out of what you have invested" end
  end
  function C.debts() local my = E.my(); return E.owe() + (my.loan and my.loan.left or 0) + (my.rates and my.rates.left or 0) end
  function C.plan()
    local why = C.whyPlan()
    if why then return vh.notify("Trustee: " .. why) end
    local my, all, had = E.my(), C.debts(), math.floor(E.invested())
    for _, b in ipairs(my.bills) do E.settled(b) end
    for _, id in ipairs(my.rates and my.rates.offences or {}) do vh.emit("record_set", {id = id, state = "paid"}) end
    my.bills, my.loan, my.rates, my.force, my.garnish = {}, nil, nil, 0, 0
    for k in pairs(my.put) do my.put[k] = 0 end
    for _, t in ipairs(my.terms) do my.signed["term" .. t.no] = nil end
    my.stock, my.terms, my.signed.loan = {}, {}, nil
    my.plan, my.broke = {left = PLAN_DAYS, debt = all, paid = had}, PLAN_DAYS
    E.rate(360 - my.score, "a plan with a trustee")
    E.book("trustee: a plan for " .. money(all) .. " of debt")
    E.mail("Trustee: your plan", "For ten days two fifths of what you earn above " .. money(S.cost(FREE)) .. " a day go to those you owe. Your cash, your home and your cars stay yours, your investments went in. After that the rest is forgiven.", "bank", "plan")
    vh.notify("Trustee: your plan begins. Ten days, then you are free")
    E.save() E.say()
  end
  local function planDay()
    local my = E.my()
    local p = my.plan
    if not p then return end
    for _, b in ipairs(my.bills) do
      if b.from == "Trustee" and b.age >= 4 then
        my.plan = nil
        E.rate(300 - my.score, "the plan with the trustee failed")
        E.mail("Trustee: the plan has ended", "You did not pay your part. What was left of the old debt is due again.", "bank", "bills")
        return E.bill("Trustee", "the old debt, less what you paid", math.max(1, p.debt - p.paid))
      end
    end
    local part = math.min(p.debt - p.paid, math.floor(math.max(0, my.inToday - S.cost(FREE)) * 0.4))
    p.left = p.left - 1
    if part > 0 then p.paid = p.paid + part; E.bill("Trustee", "your part of today", part) end
    if p.left > 0 and p.paid < p.debt then return end
    my.plan, my.broke = nil, 0
    E.rate(math.max(0, 480 - my.score), "a plan with the trustee kept to the end")
    E.book("trustee: the plan is done, " .. money(math.max(0, p.debt - p.paid)) .. " forgiven")
    E.mail("Trustee: you are free", "You kept to the plan. " .. money(math.max(0, p.debt - p.paid)) .. " are forgiven, and the banks talk to you again. Good luck.", "bank", "score")
    vh.notify("Trustee: the plan is done. You owe nobody anything")
  end
  function C.debtsPage()
    local my, all = E.my(), C.debts()
    local p = {title = "Debts", {kind = "head", text = "All you owe", right = money(all), tone = all > 0 and "warn" or "good"}}
    if my.plan then add(p, {text = "Plan with a trustee", sub = my.plan.left .. " days to go", right = money(my.plan.paid) .. " of " .. money(my.plan.debt), open = "plan"}) end
    if my.rates then add(p, {text = "Instalments", sub = my.rates.days .. (my.rates.days == 1 and " part to go" or " parts to go"), right = money(my.rates.left), tone = "warn"}) end
    if my.force > 0 then add(p, {kind = "text", tone = "bad", text = ({"Next they take a third of your wages.", "A third of each wage goes to your bills. Next come your savings.", "Your savings were taken. Next comes a car.", "A third of each wage goes to your bills."})[my.force] .. " It stops as soon as nothing is late."}) end
    add(p, {kind = "button", text = "Ask for instalments", why = C.whyParts(), on = function() C.partsTalk("Tax office") end})
    add(p, {kind = "button", text = "A plan with a trustee", why = C.whyPlan(), confirm = "For ten days two fifths of what you earn above " .. money(S.cost(FREE)) .. " a day go to your debts, your investments at once. Then the rest is forgiven. Begin?", on = C.plan})
    add(p, {kind = "text", tone = "quiet", text = "Never paid: after five days a letter, after seven a third of each wage, after ten the savings, after thirteen a car. Never your home."})
    return p
  end
  function C.planPage()
    local my = E.my()
    local l = my.plan
    if not l then return {title = "Your plan", {kind = "text", text = "No plan runs."}} end
    return {title = "Your plan", {kind = "bar", text = l.left == 1 and "1 day to go" or l.left .. " days to go", right = money(l.paid) .. " of " .. money(l.debt), value = 1 - l.left / PLAN_DAYS, tone = "warn"},
      {kind = "text", text = "What you earn above " .. money(S.cost(FREE)) .. " a day: two fifths go to those you owe. Pay your part within four days, then the rest is forgiven at the end."}}
  end

  -- ---------------------------------------------------------------- cover
  local function price(c) return math.max(1, math.floor(c.price * E.level() * M.mode().cost + 0.5)) end
  function C.insure(c, on)
    local my = E.my()
    my.cover[c.id] = on or nil
    my.signed["ins:" .. c.id] = on and my.days or nil
    if on then E.mail(c.name .. ": your policy", c.sub .. ". " .. money(price(c)) .. " a week, from today.", "bank", "insurance") end
    E.save() E.say()
  end
  function C.coverRows(p)
    local my = E.my()
    for _, c in ipairs(COVER) do
      local on = my.cover[c.id] == true
      add(p, {text = c.name, sub = c.sub .. ", " .. money(price(c)) .. " a week", right = on and "on" or "off", tone = on and "good" or "quiet",
              confirm = on and "Cancel it?" or "Take it out for " .. money(price(c)) .. " a week?", on = function() C.insure(c, not on) end})
    end
  end
  function C.covered(kind, from, amount)         -- a bill comes: what is left of it for you, and who paid the rest
    local my = E.my()
    if kind == "medical" then my.sick = true end
    if kind == "damage" and my.cover.liability and from ~= "Your insurance" and from ~= "Small claims court" and from ~= "Storm repairs" then return math.min(amount, 250), "liability insurance" end
    if (kind == "legal" or from == "Lawyer") and my.cover.legal then return amount - math.floor(amount * 0.8), "legal insurance" end
    return amount
  end
  local function pays(sum, name)
    local my = E.my()
    my.held = my.held + sum                      -- comes into the account by the way of the held money
    E.book(name .. ": " .. money(sum) .. " for you")
    E.mail(name .. ": we pay", money(sum) .. " are on their way to your account.", "bank", "insurance")
  end
  local function sickDay()
    local my = E.my()
    local hurt = my.sick
    my.sick = nil
    if my.src and (my.src.wage or 0) > 0 then my.sickPaid = 0 return end      -- you worked: the next time counts anew
    if my.sickPaid > 0 and my.sickPaid < 3 then hurt = true end
    if not hurt or not my.cover.work or my.sickPaid >= 3 then return end
    local sum, days = 0, {}
    for _, s in ipairs(my.slips) do if my.days - s.day <= 7 then sum, days[s.day] = sum + s.sum, true end end
    local count = 0
    for _ in pairs(days) do count = count + 1 end
    sum = count > 0 and math.floor(sum / count * 0.6) or 0
    if sum < 1 then return end
    my.sickPaid = my.sickPaid + 1
    pays(math.min(sum, 5000), "Loss of work")
  end
  vh.on("expense", function(_, v)
    local my = E.my()
    local sum = my and type(v) == "table" and math.tointeger(tonumber(v.sum))
    if not sum or sum < 1 or sum > 2000000 then return end
    if v.from == "business" and v.damage == true and my.cover.business then pays(math.floor(sum * 0.7), "Business insurance"); return E.save() end
    if v.kind == "invest" and v.from == "business" and v.till ~= true then proof("business") end
    if v.kind == "home" and v.from == "home" and v.free == true and (tonumber(v.sum) or 0) >= 2000 then proof("home") end
  end)
  vh.on("docs_ask", function()
    local my, list = E.my(), {}
    if not my then return end
    for _, c in ipairs(COVER) do
      if my.cover[c.id] then
        list[#list + 1] = {id = "ins:" .. c.id, group = "Insurance", name = c.name, sub = money(price(c)) .. " a week", tone = "good", app = "economy.bank", path = "insurance", items = {
          {kind = "card", text = c.name, right = "valid", tone = "good", fields = {{"Premium", money(price(c)) .. " a week"}, {"Since", "day " .. (my.signed["ins:" .. c.id] or my.days)}}}, {kind = "text", text = c.sub .. "."},
          {text = "End this contract", act = "end", danger = true, confirm = "Cancel it?"}}}
      end
    end
    vh.emit("docs", {from = "economy.cover", list = list})
  end)
  vh.on("doc_do", function(_, v)
    if not E.my() or type(v) ~= "table" or v.from ~= "economy.cover" or v.act ~= "end" then return end
    for _, c in ipairs(COVER) do if v.id == "ins:" .. c.id and E.my().cover[c.id] then C.insure(c, false); vh.notify(c.name .. ": your contract has ended") end end
  end)

  -- ---------------------------------------------------------------- a new car
  local function registerCases()
    local my = E.my()
    for i = #my.unreg, 1, -1 do if my.cars[my.unreg[i].key] then vh.emit("office_case_drop", {from = "economy", id = "reg:" .. my.unreg[i].key}); table.remove(my.unreg, i) end end
    if not E.cfg.duty then return end
    for _, c in ipairs(my.unreg) do
      vh.emit("office_case", {from = "economy", id = "reg:" .. c.key, office = "licence", title = "Register " .. c.name, text = "You have bought it, now it needs papers. Road tax comes once a week.", acts = {{act = "register", text = "Register it", right = money(E.REGISTER)}}})
    end
  end
  vh.on("car_bought", function(_, v)
    local my = E.my()
    if not my or type(v) ~= "table" then return end
    proof("car")
    local key = type(v.model) == "string" and vh.find_model(v.model)
    key = key and string.format("%X", key)
    if not key or v.trade == true or my.cars[key] or not E.cfg.duty then return end
    for _, c in ipairs(my.unreg) do if c.key == key then return end end
    my.unreg[#my.unreg + 1] = {key = key, name = tostring(v.name or v.model):sub(1, 40)}
    if #my.unreg > 5 then table.remove(my.unreg, 1) end
    E.mail("Motor vehicle office: your new car", tostring(v.name or v.model):sub(1, 40) .. " has to be registered: in Licences, Vehicle papers, or at a counter of ours. Without papers the police write a fine.", "papers", "cars")
    registerCases()
    E.save()
  end)
  function C.carRows(p)
    if not E.cfg.duty then return end
    for _, c in ipairs(E.my().unreg) do
      if not E.my().cars[c.key] then add(p, {kind = "button", text = "Register " .. c.name, confirm = "Register it for " .. money(E.REGISTER) .. "?", on = function() E.registerKey(c.key, c.name); registerCases() end}) end
    end
  end

  -- ---------------------------------------------------------------- counters
  function C.tell()
    local my = E.my()
    if not my then return end
    if not C.whyParts() then vh.emit("office_case", {from = "economy", id = "parts", office = "tax", title = "Your open bills", text = money(E.owe()) .. " are open. We can make instalments of it.", acts = {{act = "talk", text = "Let us talk about instalments"}}})
    else vh.emit("office_case_drop", {from = "economy", id = "parts"}) end
    registerCases()
  end
  vh.on("office_ask", function() if E.my() then X.tell(); C.tell() end end)
  vh.on("office_do", function(_, v)
    if not E.my() or type(v) ~= "table" or v.from ~= "economy" then return end
    local text, ok, more = X.did(v)
    if not text and v.id == "parts" then
      ok = C.partsTalk(tostring(v.clerk or "Tax office"))
      more = ok
      text = ok and "Let us see what you can spare." or C.whyParts() or "Not now, please come back."
    elseif not text and tostring(v.id):find("^reg:") then
      local key = v.id:sub(5)
      for _, c in ipairs(E.my().unreg) do if c.key == key then ok = E.registerKey(c.key, c.name) end end
      text = ok and "Here are your papers. Drive carefully." or "That is done already."
      registerCases()
    end
    vh.emit("office_said", {from = "economy", id = v.id, text = text or "There is nothing open any more.", ok = ok == true, more = more == true or nil})
  end)

  -- ---------------------------------------------------------------- the day and the second
  function C.newDay()                            -- before the day's sums are set back
    local my = E.my()
    partsDay()
    planDay()
    steps()
    sickDay()
    if my.days % 7 == 5 then for _, c in ipairs(COVER) do if my.cover[c.id] then E.bill(c.name, "one week", price(c)) end end end
    local l = my.loan
    if l and l.kind and not l.proof then
      l.age = (l.age or 0) + 1
      if l.age == 3 then
        l.rate = l.rate * 2
        E.rate(-20, "a loan not used for what it was meant for")
        E.mail("Bank: what was the loan for?", "We have seen nothing of it. The interest is " .. string.format("%.1f %%", l.rate * 100) .. " a day from now on.", "bank", "loan")
      end
    end
  end
  function C.tick(now) garnish(now) end
  function C.fields(t)                           -- for the event "economy"
    local my = E.my()
    t.employed = X.employed()
    t.debt = C.debts()                           -- dollars you owe here: whoever lends as well may look at it
    local cars = {}                              -- the cars the policy covers, by the key of their model: it is asked for on foot as well
    if my.carInsured then for k in pairs(my.cars) do cars[k] = true end end
    t.insured = {health = my.insured, car = my.carInsured, cars = cars, every = not E.cfg.duty or nil, liability = my.cover.liability == true, legal = my.cover.legal == true, work = my.cover.work == true, business = my.cover.business == true}
    t.plan = my.plan and my.plan.left or nil
  end
  function C.stop() talking, seizing = false, nil end
  return C
end
