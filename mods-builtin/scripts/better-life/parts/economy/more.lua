-- Economy, second file: what came with version 0.5. Loaded by main.lua, which gives it E: its own functions and the character's money
-- matters (E.my(), a table that is another one after a change of the character, so it is asked for each time).
--   the balance       three settings: what a day costs, what work pays (event "economy": pay, pays, cost), what shops cost and bring
--   where it is from  the event "income" says for what a dollar was paid; what nobody announced is "unexplained"
--   the frozen bank   prove it, tell a story, or send a lawyer. All three only end the freeze: the money goes back through the same
--                     bookings as ever (freezeTick in main.lua), nothing here moves it
--   the tax return    once a week: what the car and the goods cost you comes off; who cheats may be looked at
--   the collector     somebody in person when a bill is four days old: pay, instalments, a pledge, or walk away
--   suspicion.lua     what the insurance thinks of too many reports: over 40 of 100 the expert asks before there is money
--   a claim           the car insurance looks at the damage and pays into the account; after it the premium is higher. An accident it pays for
--                     (event "car_claim" {fault = "own" or "other", sum}) counts the same, one that was not your fault changes nothing. A week
--                     takes one claim off again, and who drives well ("driving_style") pays 15 % less
--   the market        what the city talks about ("headlines") moves the shares
--   ledger.lua is loaded last: the account book the menu keeps, who paid what, the four pots, the comparison after a load
--   taxes.lua and credit.lua are loaded at the end: how income is taxed and audited; the score, loans with a purpose, instalments,
--   what happens to a debt that is never paid, a plan with a trustee, four more insurances

return function(vh, S, E)
  local M = {}
  local n, money = E.n, E.money
  local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
  local function log(...) vh.log("economy: " .. string.format(...)) end
  local function whole(v) return math.floor(tonumber(v) or 0) end

  -- ---------------------------------------------------------------- the balance
  -- A day of the game counts as a month, so what a home costs comes every day. Food and phone, rent, electricity, water: dollars a day.
  local A_DAY = {{0, 0, 0, 0}, {400, 0, 0, 0}, {500, 1200, 200, 100}, {900, 3000, 400, 200}, {3000, 9500, 1000, 500}}
  -- What an hour of real time brings as the mods pay by themselves, in each of the five ranks (what a job adds of its own is in it).
  -- Worked out by tests/money_test.lua from the mods' own pay functions with a model of the ways and the time, not measured in the
  -- game. The log measures it ("economy: taxi: 12 jobs, ..., n an hour"). A job with one number pays the same in every rank.
  local HOUR = {taxi = {4000, 4800, 5500, 5800, 6000}, courier = {12700, 13700, 14300, 14300, 14300}, ["police-duty"] = {9000, 10100, 11300, 12400, 13500},
                ["city-jobs"] = {9900, 10800, 11100, 11100, 11100}, work = {4200, 4000, 4200, 4600, 4600}, business = {4000}, ["air-service"] = {2500, 3600, 4600, 6200, 7000},
                harbour = {2100, 2600, 3100, 5000, 5600}, ["train-driver"] = {3100}, ["city-careers"] = {4000, 5750, 7500, 9250, 11000}}
  local START, TOP = 4000, 11000                  -- dollars an hour for ordinary work: at first, and in the highest rank
  local MODES = {
    {name = "As before", pay = 1, cost = 1, shops = 1},
    {name = "Balanced", pay = 0.5, cost = 1.5, shops = 6, wage = 1, life = 1},
    {name = "Strict", pay = 0.35, cost = 2, shops = 4, wage = 0.7, life = 1.5},
  }
  M.MODES, M.HOUR, M.START, M.TOP = MODES, HOUR, START, TOP
  function M.mode() return MODES[E.cfg.balance] or MODES[1] end
  function M.monthly() return M.mode().life ~= nil end
  function M.life(old)                            -- {name, food, rent, electricity, water}: a day and three times a week, or all a day
    local f = M.mode().life
    if not f then return old end
    local d = A_DAY[E.cfg.life]
    return {old[1], d[1] * f, d[2] * f, d[3] * f, d[4] * f}
  end
  local ranks, ranksAt, jobRanks = {}, -1e9, {}
  vh.on("work", function(_, v) if type(v) == "table" and type(v.ranks) == "table" then ranks, ranksAt = v.ranks, vh.ticks() end end)
  vh.on("job_offer", function(_, v)               -- without the part Work a job's own rank counts
    if type(v) == "table" and type(v.from) == "string" and tonumber(v.rank) then
      local most = math.max(1, tonumber(v.ranks) or 5)
      jobRanks[v.from] = most > 1 and 1 + (clamp(v.rank, 1, most) - 1) * 4 / (most - 1) or 1
    end
  end)
  local function rankOf(id) return clamp(vh.ticks() - ranksAt < 60000 and tonumber(ranks[id]) or jobRanks[id] or 1, 1, 5) end
  function M.pays()                               -- one factor for each job, nil: nothing is weighed
    local m = M.mode()
    if not m.wage then return nil end
    local out = {}
    for id, h in pairs(HOUR) do
      local r = rankOf(id)
      local low = math.floor(r)
      local a, b = h[low] or h[1], h[low + 1] or h[low] or h[1]      -- the police have six ranks: between two of ours
      out[id] = math.floor((START + (TOP - START) * (r - 1) / 4) * m.wage / (a + (b - a) * (r - low)) * 1000 + 0.5) / 1000
    end
    return out
  end

  -- ---------------------------------------------------------------- where the money comes from
  local KINDS = {{"wage", "Wages"}, {"rent", "Rent"}, {"shop", "Shops"}, {"sale", "Sales"}, {"prize", "Prizes"}, {"gift", "Gifts"}, {"dirty", "Under the table"}, {"back", "Paid back and the like"}, {"none", "Unexplained"}}
  local WORD = {}
  for _, k in ipairs(KINDS) do WORD[k[1]] = k[2] end
  M.KINDS = KINDS
  -- The share that is taxed. A sale: half, the rest is what you paid for it. Under the table: nobody at the office knows of it.
  local TAXED = {wage = 1, rent = 1, shop = 1, sale = 0.5, prize = 1, gift = 0, dirty = 0, back = 0, none = 1}      -- back: a mod booked it and did not call it income
  local CLEAN = {wage = true, rent = true, shop = true, sale = true, prize = true, gift = true, back = true}
  local NAMES = {["police-duty"] = "Leonida police", ["city-careers"] = "Your firm", ["city-jobs"] = "The city", taxi = "Downtown Cab", courier = "Courier service", business = "Your business", home = "Your homes", backroom = "Somebody",
                 ["street-race"] = "Race office", ["car-trade"] = "Car trade", work = "Day labour", ["air-service"] = "Air service", harbour = "The harbour", ["photo-mode"] = "A picture agency",
                 ["train-driver"] = "The railway", bounty = "Bail office", ["speed-records"] = "Duels", ["city-traffic"] = "People you helped", ["street-life"] = "The street", phone = "Small ads", economy = "Bank and offices", laundrette = "Laundrette", court = "The court", prison = "The prison", injuries = "Clinics", shops = "Shops", market = "The market", needs = "Food and drink",
                 rides = "Rides", ["night-out"] = "Going out", conversations = "People you met", friends = "Friends", ["traffic-law"] = "Traffic police", ["traffic-stop"] = "Traffic police", ["city-services"] = "City services",
                 outdoors = "Hunting and fishing", ["big-jobs"] = "Somebody", licence = "Driving school", ["car-care"] = "Car care", ["two-lives"] = "Jason and Lucia", pet = "Your pet", partner = "Your partner", crew = "Your crew"}
  local function source(from) return NAMES[from] or (tostring(from):gsub("%-", " "):gsub("^%l", string.upper)) end
  M.source = source
  local told = {}                                 -- announced, not seen in the wallet or account yet: {kind, sum, till}
  local worked = {}                               -- from -> {sum, minutes, jobs}: what a job really brings, for the log (this session)
  local G                                         -- glance.lua: the money at a glance
  local X, C, L, W                                -- taxes.lua, credit.lua, ledger.lua, suspicion.lua

  function M.fresh(s)                             -- the fields of a character, out of what was saved
    local my = E.my()
    local function pick(t, list)
      local out = {}
      for _, k in ipairs(list) do out[k] = math.max(0, whole(type(t) == "table" and t[k])) end
      return out
    end
    local ids = {}
    for i, k in ipairs(KINDS) do ids[i] = k[1] end
    ids[#ids + 1] = "less"                        -- of the sales: what they had cost, beyond the usual half
    my.src, my.srcWas = pick(s.src, ids), type(s.srcWas) == "table" and pick(s.srcWas, ids) or nil
    my.clean = math.max(0, whole(s.clean))
    my.proof = {}
    for i, v in ipairs(type(s.proof) == "table" and s.proof or {}) do if i <= 7 then my.proof[i] = math.max(0, whole(v)) end end
    my.slips = {}
    for i, v in ipairs(type(s.slips) == "table" and s.slips or {}) do
      if i <= 8 and type(v) == "table" and whole(v.sum) > 0 then my.slips[#my.slips + 1] = {day = whole(v.day), from = tostring(v.from), what = tostring(v.what), sum = whole(v.sum), count = math.max(1, whole(v.count)), rate = whole(v.rate)} end
    end
    my.goal, my.aside, my.goalDone = clamp(whole(s.goal), 1, 7), clamp(whole(s.aside), 1, 4), s.goalDone == true
    local a = type(s.asked) == "table" and s.asked or nil
    my.asked = a and {sum = math.max(1, whole(a.sum)), done = a.done == true, lawyer = tonumber(a.lawyer) and math.max(1, whole(a.lawyer)) or nil} or nil
    local w = type(s.week) == "table" and s.week or {}
    my.week = {tax = math.max(0, tonumber(w.tax) or 0), way = math.max(0, tonumber(w.way) or 0), goods = math.max(0, tonumber(w.goods) or 0), open = math.max(0, tonumber(w.open) or 0), told = w.told == true or nil}
    local r = type(s.ret) == "table" and s.ret or nil
    my.ret = r and {tax = whole(r.tax), way = tonumber(r.way) or 0, goods = whole(r.goods), day = whole(r.day)} or nil
    X.fresh(my, s)
    my.claims, my.claimDay = clamp(whole(s.claims), 0, 5), tonumber(s.claimDay) and whole(s.claimDay) or -99
    my.hitDay, my.style, my.styleDay = tonumber(s.hitDay) and whole(s.hitDay) or nil, tonumber(s.style) and clamp(whole(s.style), 0, 100) or nil, tonumber(s.styleDay) and whole(s.styleDay) or nil
    my.dunned, my.ratesDay, my.walked = tonumber(s.dunned) and whole(s.dunned) or -99, tonumber(s.ratesDay) and whole(s.ratesDay) or -99, whole(s.walked)
    C.fresh(my, s)
    if W then W.fresh(my, s) end
    if G then G.fresh(my, s) end
    if L then L.fresh(my, s) end
    told = {}
  end
  local function slip(from, what, sum)
    local my = E.my()
    local first = my.slips[1]
    if first and first.day == my.days and first.from == from then first.sum, first.count, first.what = first.sum + sum, first.count + 1, what
    else table.insert(my.slips, 1, {day = my.days, from = from, what = what, sum = sum, count = 1, rate = X.rate(M.taxable() + sum)}); my.slips[9] = nil end
  end
  vh.on("income", function(_, v)
    local my = E.my()
    local sum = my and type(v) == "table" and math.tointeger(tonumber(v.sum))
    if not sum or sum < 1 or sum > 2000000 then return end
    local kind, from = WORD[v.kind] and v.kind ~= "none" and v.kind or "wage", tostring(v.from or "somebody"):sub(1, 30)
    local paid = kind == "sale" and tonumber(v.cost)      -- a dealer says what it had cost: only the profit is taxed
    -- open: what of it the account book has not shown yet; came: what was seen in the wallet or the account
    told[#told + 1] = {kind = kind, sum = sum, from = from, all = sum, open = sum, came = 0, till = vh.ticks() + 60000, less = paid and clamp(paid / sum, 0, 1) - 0.5 or nil}
    if L then L.named(from, sum, told[#told]) end
    if #told > 40 then table.remove(told, 1) end
    if kind == "wage" then slip(from, tostring(v.what or "work"):sub(1, 40), sum) end
    if G then G.income(from, sum, kind) end
    log("income: %s, %s, %d, %s", from, kind, sum, tostring(v.what or ""))
  end)
  local WORKSHOP = {business = true, taxi = true, courier = true, ["city-jobs"] = true, ["air-service"] = true, harbour = true}      -- firms of your own
  M.WORKSHOP = WORKSHOP
  vh.on("expense", function(_, v)                 -- goods and repairs of your own business: they come off in the tax return
    local my = E.my()
    local sum = my and type(v) == "table" and tonumber(v.sum)
    if not sum or sum < 1 or sum > 2000000 then return end
    if G then G.expense(tostring(v.from or ""), math.floor(sum), v.kind, v.free == true) end
    if WORKSHOP[v.from] and v.kind ~= "invest" then my.week.goods = my.week.goods + math.floor(sum) end      -- a dealer in cars says it with the sale ("cost")
  end)
  -- The logbook (part dashboard) tells each drive when it is over, and whether it was one for work: only those lower the tax. way counts
  -- every metre at first, open is what of it nobody has told us about yet; without that part, or with an older one, way stays as it is.
  vh.on("trip", function(_, v)
    local my = E.my()
    local m = my and type(v) == "table" and type(v.work) == "boolean" and tonumber(v.metres)
    if not m or m < 0 or m > 2000000 then return end
    local w = my.week
    w.way = math.max(0, w.way - math.min(w.open, m)) + (v.work and m or 0)
    w.open, w.told = 0, true
    log("logbook: %d m, %s, %d m for work this week", m // 1, v.work and "work" or "private", w.way // 1)
    E.save()
  end)
  vh.on("trip_fix", function(_, v)                -- a drive of this week is work, or private, after all
    local my = E.my()
    local m = my and type(v) == "table" and type(v.work) == "boolean" and tonumber(v.metres)
    if not m or m < 0 or m > 2000000 or (tonumber(v.day) or 0) < S.day() - (my.days - 1) % 7 then return end
    my.week.way = math.max(0, my.week.way + (v.work and m or -m))
    E.save()
  end)
  -- An income is over: what neither the book nor your money ever showed was never paid. It goes off the payslip and out of the glance.
  local function never(t)
    local rest = t.all - math.max(t.came, t.all - t.open)
    if not (L and L.on) or rest < 1 then return end
    log("income: %s said %d, %d of it never came", t.from, t.all, rest)
    if t.kind == "wage" then
      for i, s in ipairs(E.my().slips) do if s.from == t.from then s.sum = s.sum - rest; if s.sum < 1 then table.remove(E.my().slips, i) end break end end
    end
    if G then G.income(t.from, -rest, t.kind) end
  end
  function M.booked(from, sum)                    -- a mod has booked SUM -> what of it no income told so far names
    for pass = 1, 2 do                            -- the very sum first, then the same mod
      for _, t in ipairs(told) do
        if sum > 0 and t.open > 0 and vh.ticks() <= t.till and (pass == 1 and t.open == sum or pass == 2 and t.from == from) then
          local part = math.min(sum, t.open)
          t.open, sum = t.open - part, sum - part
        end
      end
    end
    return sum
  end
  -- What grew by CHANGE: whose money was it. CASH and BANK: how the two moved. Answers how much of a deposit nobody can explain.
  function M.came(change, cash, bank)
    local my, now = E.my(), vh.ticks()
    local left, clean = math.max(0, change), 0
    while told[1] and now > told[1].till do never(table.remove(told, 1)) end
    while left > 0 and told[1] do
      local t = told[1]
      local part = math.min(left, t.sum)
      my.src[t.kind] = my.src[t.kind] + part
      if t.less then my.src.less = math.max(0, math.floor((my.src.less or 0) + part * t.less)) end
      if CLEAN[t.kind] then clean = clean + part end
      t.sum, t.came, left = t.sum - part, t.came + part, left - part
      if t.sum < 1 then table.remove(told, 1) end
    end
    if left > 0 and L then                        -- a mod booked it and called it nothing: the account book has its name
      local list
      list, left = L.take(left)
      for _, x in ipairs(list) do
        local kind = L.DARK[x[1]] and "dirty" or "back"
        my.src[kind] = my.src[kind] + x[2]
        if CLEAN[kind] then clean = clean + x[2] end
        if G then G.income(x[1], x[2], kind) end
      end
      L.odd(left)
    end
    if left > 0 then my.src.none = my.src.none + left; if G then G.income("none", left, "none") end end
    if G and change < 0 then G.went(-change) end
    local known = clean                           -- came straight into the account, or is carried there out of the wallet
    if bank > 0 and cash < 0 then known = known + math.min(my.clean, -cash) end
    my.clean = my.clean + clean
    if bank > 0 then my.clean = math.max(0, my.clean - math.min(bank, known)) end
    my.clean = math.min(my.clean, math.max(0, vh.cash() or 0))
    return math.max(0, bank - known)
  end
  function M.skip(sum)                            -- a sale by a notary, told as income as well: it is not looked for any more
    for i, t in ipairs(told) do if t.sum == sum then table.remove(told, i) return end end
  end
  function M.taxable()                            -- of today's income: what the office hears of
    local my = E.my()
    local off = 0
    for k, share in pairs(TAXED) do off = off + my.src[k] * (1 - share) end
    off = off + (my.src.less or 0)
    return math.max(0, my.inToday - math.floor(off))
  end
  function M.today()
    local my, out = E.my(), {}
    for _, k in ipairs(KINDS) do if my.src[k[1]] > 0 then out[#out + 1] = {k[2], my.src[k[1]], k[1]} end end
    return out
  end
  function M.line()                               -- for the page
    local out = {}
    for _, c in ipairs(M.today()) do out[#out + 1] = c[1] .. " " .. money(c[2]) end
    return #out > 0 and table.concat(out, ", ") or "nothing yet"
  end
  vh.on("job_over", function(_, v)
    if type(v) ~= "table" or type(v.from) ~= "string" then return end
    local w = worked[v.from] or {sum = 0, minutes = 0, jobs = 0}
    worked[v.from] = w
    w.sum, w.minutes, w.jobs = w.sum + math.max(0, tonumber(v.pay) or 0), w.minutes + math.max(0, tonumber(v.minutes) or 0), w.jobs + 1
    if G then G.job(v.from, math.max(0, tonumber(v.pay) or 0), math.max(0, tonumber(v.minutes) or 0), v.good ~= false) end
    if w.minutes > 0 then log("%s: %d jobs, %d dollars in %.1f minutes, %d an hour", v.from, w.jobs, w.sum // 1, w.minutes, w.sum / w.minutes * 60 // 1) end
  end)
  function M.measured()
    local best, name = 0, nil
    for from, w in pairs(worked) do if w.minutes >= 1 and w.sum / w.minutes * 60 > best then best, name = w.sum / w.minutes * 60, from end end
    return name and string.format("%s, %s an hour", source(name), money(best)) or "nothing yet"
  end

  -- ---------------------------------------------------------------- the frozen account
  local REPORT = 10000
  local record = {}                               -- of the police: {open, warrant}
  vh.on("record", function(_, v) if type(v) == "table" then record = {open = tonumber(v.open) or 0, warrant = v.warrant == true, at = vh.ticks()} end end)
  function M.record() return (record.open or 0) > 0 end
  function M.warrant() return record.warrant == true and vh.ticks() - record.at < 30000 end
  function M.frozen(sum)                          -- it begins: what the bank asks about
    local my = E.my()
    my.asked = {sum = math.max(1, sum > 0 and math.floor(sum) or REPORT)}
  end
  local function asked()                          -- frozen by an older version, or by the test row
    local my = E.my()
    if my.frozen > 0 and not my.asked then M.frozen(0) end
    return my.frozen > 0 and my.asked or nil
  end
  function M.known()                              -- clean income of the last seven days and today
    local my, sum = E.my(), 0
    for _, v in ipairs(my.proof) do sum = sum + v end
    for k in pairs(CLEAN) do sum = sum + my.src[k] end
    return sum
  end
  function M.share() local a = asked(); return a and clamp(M.known() / a.sum, 0, 1) or 0 end
  function M.thaw(text)                           -- free: main.lua's release, the money comes back by the usual booking
    local my = E.my()
    my.asked = nil
    E.book(text)
    E.release()
  end
  local offences = 0
  local function offence(what, grade, evidence, fine)
    offences = offences + 1
    vh.emit("offence", {id = string.format("economy:%d.%d", S.minute(), offences), from = "economy", what = what, grade = grade, seen = "officer", evidence = evidence, who = "Bank", fine = fine, area = S.area(), day = S.day()})
    S.deed("fraud", {points = -2, seen = "officer", who = "Bank"})
  end
  M.offence = offence
  function M.prove()
    local my, a = E.my(), asked()
    if not a then return vh.notify("Bank: nothing is frozen") end
    if a.done then return vh.notify("Bank: we have heard your side") end
    local share = M.share()
    a.done = true
    log("proof: %d of %d explained, share %.2f", M.known(), a.sum, share)
    if share >= 0.8 then return M.thaw("the bank has seen where your money comes from") end
    local days = math.max(1, math.ceil(my.frozen * (1 - share)))
    if days < my.frozen then
      my.frozen = days
      E.book("the bank has seen some of your papers: " .. days .. " days left")
      vh.notify("Bank: that explains a part of it. " .. days .. (days == 1 and " day" or " days") .. " left")
    else vh.notify("Bank: your papers do not explain this money. We go on looking") end
    E.save()
  end
  function M.story()
    local my, a = E.my(), asked()
    if not a then return vh.notify("Bank: nothing is frozen") end
    if a.done then return vh.notify("Bank: we have heard your side") end
    a.done = true
    if math.random() < 0.35 + M.share() * 0.5 then return M.thaw("the bank believed your story") end
    my.frozen = my.frozen + 2
    E.rate(-20, "a false statement to the bank")
    E.book("the bank did not believe your story: two more days")
    E.mail("Bank: your statement", "What you told us is not true. We have passed it on to the police, and your account stays frozen for two more days.", "bank", "frozen")
    vh.notify("Bank: that story is false. Two more days, and it goes into your record")
    offence("a false statement to the bank", 1, 60, 250)
    E.save()
  end
  function M.fee() return S.cost(math.floor(clamp(800 + (E.my().held or 0) * 0.02, 800, 12000))) end
  function M.lawyer()
    local my, a = E.my(), asked()
    if not a then return vh.notify("Bank: nothing is frozen") end
    if a.lawyer then return vh.notify("Lawyer: I am at it, " .. a.lawyer .. " more hours") end
    local fee = M.fee()
    if (vh.cash() or 0) >= fee and vh.cash_take(fee, "Lawyer") then E.mine(-fee); E.book("lawyer: " .. money(fee) .. " paid")
    else E.bill("Lawyer", "your account at the bank", fee) end      -- the money is held, after all
    a.lawyer = 4
    vh.notify("Lawyer: I talk to the bank. Give me four hours of the clock")
    E.save()
  end
  function M.hours(count)                         -- of the game's clock
    local my = E.my()
    local a = my.frozen > 0 and my.asked
    if a and a.lawyer then
      a.lawyer = a.lawyer - count
      if a.lawyer < 1 then
        E.mail("Lawyer: the bank has given in", "They had nothing in their hands. Your account is free, and what was held is on its way back.", "bank")
        M.thaw("your lawyer has freed the account")
      end
      E.save()
    end
  end
  function M.frozenPage()
    local my, a = E.my(), asked()
    if not a then return {title = "Your account", {kind = "text", text = "Your account is free."}} end
    local share = M.share()
    local heard = a.done and "They have heard your side" or nil
    return {title = "Your account",
      {kind = "head", text = "Frozen", right = my.frozen == 1 and "1 day left" or my.frozen .. " days left", sub = "Held: " .. money(my.held), tone = "bad"},
      {kind = "text", text = "The bank wants to know where " .. money(a.sum) .. " came from. Wages, rent, your shops, sales and prizes of the last seven days count. Nothing is lost: what is held comes back in any case."},
      {kind = "bar", text = "What you can explain", right = money(M.known()), value = share, tone = share >= 0.8 and "good" or share >= 0.4 and "warn" or "bad"},
      {kind = "button", text = "Show your papers", why = heard, confirm = share >= 0.8 and "Show them your payslips? They explain it." or "Show them your payslips? They explain a part of it, that shortens the wait.", on = M.prove},
      {kind = "button", text = "Tell them a story", danger = true, why = heard, confirm = "Make something up? If they don't believe it, it takes two days longer and goes into your record.", on = M.story},
      {kind = "button", text = "Send a lawyer", why = a.lawyer and "At it, " .. a.lawyer .. " more hours" or nil, confirm = "Pay " .. money(M.fee()) .. " for a lawyer? After four hours of the clock the account is free. Without the cash it becomes a bill.", on = M.lawyer},
      {kind = "text", tone = "quiet", text = "Or wait: it ends by itself."}}
  end

  -- ---------------------------------------------------------------- the household
  local GOALS, ASIDE = {0, 5000, 10000, 25000, 50000, 100000, 250000}, {0, 10, 25, 50}
  function M.costs()                              -- {name, dollars a day} at today's prices
    local my, f, L = E.my(), E.level(), M.life(E.LIFE[E.cfg.life])
    local per = M.monthly() and 1 or 7
    local home = E.ownHome()
    local flat, list = home > 0 or not my.noflat, {}
    local function put(name, sum) sum = math.floor(sum + 0.5); if sum > 0 then list[#list + 1] = {name, sum} end end
    put("Food and phone", L[2] * f)
    if L[3] > 0 and not my.noflat and home == 0 then put("Rent", L[3] * f / per) end
    if flat then put("Electricity and water", (L[4] + L[5]) * f / per) end
    if home > 0 then put("Property tax", home * 0.01 / 7) end
    if E.carCount() > 0 then put("Cars", (12 + (my.carInsured and M.premium() or 0)) * E.carCount() / 7) end
    if my.insured then put("Health insurance", E.PREMIUM * f * M.mode().cost) end
    if my.loan then put("Loan", my.loan.left / my.loan.days + my.loan.left * my.loan.rate) end
    if my.rates then put("Instalments", my.rates.left / my.rates.days) end
    if C.mortgage() > 0 then put("Mortgage", C.mortgage()) end
    for _, c in ipairs(C.COVER) do if my.cover[c.id] then put(c.name, c.price * f * M.mode().cost / 7) end end
    return list
  end
  function M.goal() return GOALS[E.my().goal] end
  function M.housePage()
    local my, p, sum = E.my(), {title = "Household"}, 0
    local function add(i) p[#p + 1] = i end
    local list = M.costs()
    for _, c in ipairs(list) do sum = sum + c[2] end
    add({kind = "head", text = "What a day costs", right = money(sum), sub = "At today's prices, two hours of real time"})
    for _, c in ipairs(list) do add({text = c[1], right = money(c[2]), tone = "quiet"}) end
    if #list == 0 then add({kind = "text", text = "Your lifestyle costs nothing."}) end
    add({kind = "section", text = "Where today's money came from"})
    local came = M.today()
    for _, c in ipairs(came) do add({text = c[1], right = money(c[2]), tone = (c[3] == "none" or c[3] == "dirty") and "warn" or "good"}) end
    if #came == 0 then add({kind = "text", text = "Nothing has come in yet."}) end
    add({kind = "section", text = "A goal to save for"})
    local goal, have = GOALS[my.goal], my.put.savings
    add({kind = "step", text = "The goal", right = goal > 0 and money(goal) or "none", on = function(dir) my.goal, my.goalDone = (my.goal - 1 + dir) % #GOALS + 1, false; E.save() end})
    add({kind = "step", text = "Put aside each day", sub = "Of what came in, into savings", right = ASIDE[my.aside] > 0 and ASIDE[my.aside] .. " %" or "nothing", on = function(dir) my.aside = (my.aside - 1 + dir) % #ASIDE + 1; E.save() end})
    if goal > 0 then add({kind = "bar", text = "In your savings", right = money(have) .. " of " .. money(goal), value = clamp(have / goal, 0, 1), tone = have >= goal and "good" or "warn"}) end
    return p
  end
  local function putAside()
    local my = E.my()
    local sum = math.floor(my.inToday * ASIDE[my.aside] / 100)
    local have = vh.has("bank") and vh.bank() or 0
    if sum < 1 or my.frozen > 0 or have <= sum then return end
    local why = E.transfer(true, sum, {kind = "fund", id = "savings", name = "Savings"})
    log("put aside %d: %s", sum, why or "on its way")
  end
  local function goalReached()
    local my = E.my()
    local goal = GOALS[my.goal]
    if goal < 1 or my.goalDone or my.put.savings < goal then return end
    my.goalDone = true
    E.mail("Bank: you have done it", "Your savings have reached " .. money(goal) .. ". That was your goal. Well done.", "bank", "house")
    vh.notify("Bank: your savings have reached " .. money(goal))
  end

  -- ---------------------------------------------------------------- the tax return
  local MILE = 0.43                               -- dollars for each km at the wheel; where a day counts as a month, thirty times that
  function M.deduct() local r = E.my().ret; return r and math.floor(r.way / 1000 * MILE * (M.monthly() and 30 or 1)) + r.goods or 0 end
  function M.refund(cheat) local r = E.my().ret; return r and math.floor(math.min(r.tax, M.deduct() * (cheat and 2.5 or 1) * X.refundRate() / 100)) or 0 end
  E.ARRIVED.refund = function(_, got, amount)
    local my = E.my()
    if got < amount then my.held = my.held + amount - got end      -- owed to you all the same: it comes by the way of the held money
    if got > 0 then E.book("tax return: " .. money(got) .. " back"); vh.notify("Leonida tax office: " .. money(got) .. " back into your account") end
  end
  function M.file(cheat)
    local my = E.my()
    if not my.ret then return vh.notify("Leonida tax office: there is no return to file") end
    local sum = M.refund(cheat)
    if sum < 1 then my.ret = nil; S.undate("return"); vh.notify("Leonida tax office: filed, nothing comes back"); return E.save() end
    if my.frozen > 0 then return vh.notify("Leonida tax office: your account is frozen, file it later") end
    local why = E.transfer(false, sum, {kind = "refund"})
    if why then return vh.notify("Leonida tax office: not now. " .. why) end
    if cheat and sum > M.refund(false) and math.random() < ((record.open or 0) > 0 and 0.45 or 0.3) then X.audit(sum, true, my.ret.way, my.ret.goods)
    elseif not cheat then X.mayAudit(sum, my.ret.way, my.ret.goods) end
    my.ret = nil
    S.undate("return")
    vh.emit("office_case_drop", {from = "economy", id = "return"})
    E.save()
  end
  local function newWeek()
    local my = E.my()
    local w = my.week
    local open = w.told and math.min(w.open, w.way) or 0      -- a drive that still runs belongs to the week in which it ends
    my.week = {tax = 0, way = open, goods = 0, open = open, told = w.told}
    if w.tax < 1 then my.ret = nil return end
    my.ret = {tax = math.floor(w.tax), way = w.way, goods = math.floor(w.goods), day = my.days}
    my.ret.way = my.ret.way - open
    E.mail("Leonida tax office: your tax return", "The week is over. What your car and your goods cost you comes off your tax, if you say so within the next seven days.", "taxes", "return")
    S.date("return", "Last day for your tax return", S.day() + 6, S.hour())
  end
  function M.returnPage()
    local my = E.my()
    local r = my.ret
    if not r then return {title = "Tax return", {kind = "text", text = "There is no return to file. It comes once a week, if you paid any tax."}} end
    local honest, cheat = M.refund(false), M.refund(true)
    return {title = "Tax return",
      {kind = "head", text = "Paid last week", right = money(r.tax), sub = "Open until day " .. r.day + 6},
      {text = "Logbook", sub = E.distance(r.way) .. " at the wheel", right = money(r.way / 1000 * MILE * (M.monthly() and 30 or 1)), tone = "quiet"},
      {text = "Goods and repairs", right = money(r.goods), tone = "quiet"},
      {kind = "button", text = "File it as it is", confirm = "File it? " .. money(honest) .. " come back.", on = function() M.file(false) end},
      {kind = "button", text = "Round it up", danger = true, why = cheat <= honest and "There is nothing more to get" or nil, confirm = "Add a few drives that never were? " .. money(cheat) .. " come back. Three in ten are looked at.", on = function() M.file(true) end}}
  end

  -- ---------------------------------------------------------------- a claim to the car insurance
  local ANY_LOOK = {"a_m_x_aa_genpop_casual_mixed_mid_00", "a_f_x_aa_genpop_casual_mixed_mid_00"}      -- when nobody walks by whose look would fit
  local claim                                     -- {car, key, sum, q, till}: the expert is coming or looks at it
  local claimLived = tonumber(vh.store.get("claim_lived", 4800)) or 4800      -- the two days have to be lived, 40 minutes of play each
  local claimKept = claimLived                    -- as the store has it: written once a minute and at the end, each write is the whole store of Better Life
  vh.every(20000, function()
    if claimLived < 4800 and not vh.paused() then claimLived = claimLived + 20 end
    if claimLived - claimKept >= 60 or claimLived < claimKept then claimKept = claimLived; vh.store.set("claim_lived", claimLived) end
  end)
  local CAREFUL, LESS = 80, 0.85                  -- a mark of Traffic rules, and what it makes of the premium
  function M.careful() local my = E.my(); return my.style ~= nil and my.style >= CAREFUL and my.days - (my.styleDay or -99) <= 7 end
  function M.premium() return 40 * (1 + (E.my().claims or 0) * 0.25) * (M.careful() and LESS or 1) end
  vh.on("driving_style", function(_, v)
    local my, score = E.my(), type(v) == "table" and tonumber(v.score)
    if not my or not score then return end
    local was = M.careful()
    my.style, my.styleDay = clamp(whole(score), 0, 100), my.days
    if M.careful() ~= was then E.save(); if my.carInsured then E.book("car insurance: " .. (was and "no discount for careful driving any more" or "15 % less for careful driving")) end end
  end)
  vh.on("car_claim", function(_, v)               -- an accident the insurance pays for
    local my, sum = E.my(), type(v) == "table" and whole(v.sum) or 0
    if not my or sum < 1 or not my.carInsured then return end
    if v.fault ~= "own" then return E.book("car insurance: the other driver's pays " .. money(sum) .. ", your premium stays") end
    my.claims, my.hitDay = math.min(5, my.claims + 1), my.days
    if W then W.count(type(v.car) == "string" and v.car or nil, v.slow == true, sum) end
    E.book("car insurance: " .. money(sum) .. " for an accident of yours")
    E.mail("Car insurance: your accident", "We paid " .. money(sum) .. " for it. From now on your insurance costs " .. money(math.floor(M.premium() + 0.5)) .. " a week for each car. Each week takes a step of that off again.", "bank", "insurance")
    E.save()
  end)
  local function part(v) v = tonumber(v) or 1; return clamp(v > 1.5 and v / 1000 or v, 0, 1) end
  local function damage(car) return 1 - part(n("VEHICLE::GET_VEHICLE_BODY_HEALTH", car)) * 0.6 - part(n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", car)) * 0.4 end
  function M.claimWhy()
    local my, car = E.my(), E.carOf()
    if claim then return "Somebody is looking at it" end
    if not my.carInsured then return "You have no car insurance" end
    if not car then return "Sit in the damaged car" end
    if not my.cars[E.carKey(car)] then return "This car is not registered in your name" end
    if my.days - my.claimDay < 2 or claimLived < 4800 then return "One claim in two days" end
    if my.frozen > 0 then return "The account is frozen" end
    if damage(car) < 0.15 then return "There is hardly a scratch" end
  end
  local function endClaim(text)
    local c = claim
    claim = nil
    if c and c.q then S.leave(c.q, "done") end
    if text then vh.notify("Car insurance: " .. text) end
  end
  E.ARRIVED.claim = function(_, got, amount)
    local my = E.my()
    if got < amount then my.held = my.held + amount - got end
    if got > 0 then vh.notify("Car insurance: " .. money(got) .. " are in your account") end
  end
  local function settleClaim(sum)
    local my = E.my()
    local why = E.transfer(false, sum, {kind = "claim"})
    if why then return endClaim("not now. " .. why) end
    local same = my.hitDay == my.days               -- the accident of today was counted already: one accident, one step
    if not same then my.claims = math.min(5, my.claims + 1) end
    my.claimDay, my.hitDay = my.days, nil
    if W then W.count(claim and claim.key, false, sum, same) end
    claimLived = 0
    vh.store.set("claim_lived", 0)
    E.book("car insurance: " .. money(sum) .. " for the damage")
    E.save()
    endClaim(money(sum) .. (same and " for the damage. It belongs to today's accident, so your premium stays" or " for the damage. Your premium goes up by a quarter"))
  end
  local askClaim
  local function doubted(c, share)                -- suspicion.lua: too many reports, and the expert asks first
    local id = vh.talk{ped = c.q and c.q.ped or nil, name = "Insurance expert", seconds = 60, text = "You report a lot lately. Did it really happen the way you wrote it?",
      options = {{id = "truth", text = "No. I made it look worse", right = "no money"}, {id = "stick", text = "Every word of it", right = "risky"}, {id = "back", text = "I take the report back"}},
      on_answer = function(answer)
        if claim ~= c then return end
        if answer == "truth" then
          W.truth() E.save()
          return endClaim("nothing is paid. Thank you for being honest, they trust you a little more")
        elseif answer == "stick" then
          if math.random(100) > share then c.sure = true return askClaim() end
          local back = W.caught()
          return endClaim("they do not believe you. No car insurance for seven days" .. (back > 0 and ", and " .. money(back) .. " come back as a bill" or ""))
        end
        endClaim("the report is withdrawn")
      end}
    if not id then endClaim("another time") end
  end
  askClaim = function()
    local c = claim
    c.asked = true
    if W and not c.sure then
      local share = E.my().hitDay == E.my().days and W.now() or W.would(c.key, false)
      if share > W.ASK then return doubted(c, share) end
    end
    local id = vh.talk{ped = c.q and c.q.ped or nil, name = "Insurance expert", seconds = 60, text = "I make it " .. money(c.sum) .. ". Paid into your account today, and a higher premium from now on.",
      options = {{id = "yes", text = "Agreed", right = money(c.sum)}, {id = "more", text = "That is not enough"}, {id = "no", text = "Then I'd rather leave it"}},
      on_answer = function(answer)
        if claim ~= c then return end
        if answer == "yes" then return settleClaim(c.sum) end
        if answer == "more" and not c.again then
          c.again, c.sum = true, math.floor(c.sum * (math.random() < 0.5 and 1.15 or 0.85))
          return askClaim()
        end
        endClaim("nothing was claimed")
      end}
    if not id then endClaim("another time") end
  end
  function M.report()
    local why = E.my() and M.claimWhy()
    if why then return vh.notify("Car insurance: " .. why:sub(1, 1):lower() .. why:sub(2)) end
    local car = E.carOf()
    -- Each claim still on your record takes a fifth off the next one, else the insurance would pay better than any job. As before: whole.
    local full = math.floor(S.cost(5000 * damage(car))) - 250
    claim = {car = car, key = E.carKey(car), sum = math.max(100, math.floor(M.monthly() and full * (1 - 0.2 * math.min(4, E.my().claims)) or full)), since = vh.ticks()}
    vh.notify("Car insurance: an expert is on the way. Stay with the car")
    local c = claim
    vh.after(8000, function()
      if claim ~= c then return end
      if not S.there(c.car) then return endClaim("the car is gone") end
      local at, h = S.pos(c.car), n("ENTITY::GET_ENTITY_HEADING", c.car) or 0
      c.q = S.person{model = S.passer(90) or ANY_LOOK, at = {x = at.x + math.cos(h) * 2.6, y = at.y + math.sin(h) * 2.6, z = at.z}, heading = h + math.pi / 2, pose = "clipboard", name = "Insurance expert", stay = 120000, gone = function() if claim == c and not c.asked then endClaim("the expert had to go") end end}
      log("claim: damage %.2f, %d dollars, %s", damage(c.car), c.sum, c.q and "somebody is there" or "by phone")
      vh.wait(c.q and 9000 or 1500)
      if claim == c then askClaim() end
    end)
  end

  -- ---------------------------------------------------------------- the collector
  local visit                                     -- {state = "asked"/"walks"/"talks", at, id, ped, q}
  local ID = "economy:collector"
  local function payFromPut(sum)                  -- a pledge: savings first, then the funds
    local my = E.my()
    for _, f in ipairs({"savings", "fund", "shares"}) do
      local part = math.min(sum, math.floor(my.put[f] or 0))
      my.put[f], sum = my.put[f] - part, sum - part
    end
    return sum
  end
  local function endVisit(how)
    local v = visit
    if not v then return end
    visit = nil
    if v.panel then vh.note_close(v.panel) end
    if v.q then S.leave(v.q, how) elseif v.served then vh.emit("service_done", {id = ID}) end
  end
  local function walkAway()
    local my = E.my()
    my.walked = my.walked + 1
    E.rate(-10, "left the debt collector standing")
    E.book("you left the debt collector standing")
    vh.notify("Debt collector: then I come back tomorrow. This does not get cheaper")
    if my.walked >= 2 then E.bill("Debt collector", "a trip for nothing", S.cost(50)) end
    E.save()
    endVisit("walked")
  end
  local function talk()
    local v, my = visit, E.my()
    v.state = "talks"
    local all = E.owe()
    local cash, third, put = vh.cash() or 0, math.ceil(all / 3), 0
    for _, f in ipairs({"savings", "fund", "shares"}) do put = put + math.floor(my.put[f] or 0) end
    v.panel = vh.talk{ped = v.ped, name = "Debt collector", seconds = 60, text = "You owe " .. money(all) .. ", and some of it is late. How do we settle this?", options = {
      {id = "pay", text = "Pay it all in cash", right = money(all), why = (cash < all or all > 20000) and "Not enough cash in your wallet" or nil},
      {id = "rates", text = "A third now, the rest later", right = money(third), why = my.days - my.ratesDay < 7 and "Once a week at most" or cash < third and "Not enough cash in your wallet" or third > 20000 and "Too much for a wallet" or nil},
      {id = "pledge", text = "Take it from my savings", why = put < all and "There is not enough in it" or my.frozen > 0 and "The bank holds it" or nil},
      {id = "account", text = "Take it from my account", right = money(all), why = E.whyAccount(all)},
      {id = "go", text = "Walk away"}},
      on_answer = function(id)
        if visit ~= v then return end
        v.panel = nil
        local now = E.owe()
        if id == "pay" or id == "rates" then
          local sum = math.min(now, id == "pay" and now or third)
          if E.busy() or sum < 1 or not vh.cash_take(sum, "Debt collector") then vh.notify("Debt collector: the money did not come. I'll be back"); return endVisit() end
          E.mine(-sum)
          E.payOff(sum)
          if id == "rates" then my.ratesDay = my.days; for _, b in ipairs(my.bills) do b.age = 0 end end
          E.book("debt collector: " .. money(sum) .. " paid")
          vh.notify(id == "pay" and "Debt collector: all settled. Good day" or "Debt collector: the rest is not late any more. Two days")
        elseif id == "pledge" then
          if E.busy() then return endVisit() end
          local rest = payFromPut(now)              -- a bill may have come while he asked: what he takes pays bills all the same
          if now > rest then E.payOff(now - rest); E.book("debt collector: " .. money(now - rest) .. " out of your savings") end
          vh.notify(rest > 0 and "Debt collector: your savings did not cover it all. " .. money(rest) .. " is still open" or "Debt collector: taken from your savings. All settled")
        elseif id == "account" then                 -- it counts once the account shows it; until then the bills stay open
          local why = E.busy() and "The last transfer is still on its way" or E.allFromAccount()
          if why then vh.notify("Debt collector: the money did not come. I'll be back"); return endVisit() end
          E.book("debt collector: " .. money(now) .. " out of your account")
          vh.notify("Debt collector: I see the transfer. Good day")
        else return walkAway() end
        my.walked = 0
        E.save() E.say()
        endVisit()
      end}
    if not v.panel then endVisit() end
  end
  local function comes()                          -- on their own feet, from behind
    local v, p = visit, S.me()
    local at, h = S.pos(p), n("ENTITY::GET_ENTITY_HEADING", p) or 0
    local from = {x = at.x + math.sin(h) * 22, y = at.y - math.cos(h) * 22, z = at.z}
    v.q = not S.seen(from) and S.person{model = S.passer(90) or ANY_LOOK, at = from, heading = h, name = "Debt collector", stay = 150000, gone = function() if visit == v then visit = nil end end} or nil
    log("collector: %s", v.q and "somebody comes on foot" or "nobody could be made, by phone")
    if not v.q then return talk() end
    v.ped, v.state, v.at = v.q.ped, "walks", vh.ticks()
    n("TASK::TASK_GO_TO_ENTITY", v.ped, p, -1, 1.4, 2.0)
  end
  vh.on("service_state", function(_, v)
    if not visit or visit.state ~= "asked" or type(v) ~= "table" or v.id ~= ID then return end
    if v.state == "none" then visit.at = -1e9 return end
    visit.served = true
    if v.state == "here" then
      for _, p in ipairs(vh.nearby_people(40, 24)) do if tostring(p) == v.ped then visit.ped = p end end
      talk()
    elseif v.state == "gone" then visit = nil end
  end)
  local function collector(now)
    local v, my = visit, E.my()
    if v then
      if not S.free() then return endVisit() end
      local off = S.car(S.me()) and (n("ENTITY::GET_ENTITY_SPEED", S.me()) or 0) > 3      -- you drive off: nobody talks to a moving car, or stands on it
      if v.state == "asked" and now - v.at > (v.served and 120000 or 2500) then if v.served then endVisit() else comes() end
      elseif v.state == "walks" then
        if off then walkAway()
        elseif S.far(S.pos(v.ped), S.pos(S.me())) < 3.5 then n("TASK::TASK_STAND_STILL", v.ped, 60000); talk()
        elseif now - v.at > 60000 then walkAway() end
      elseif v.state == "talks" and v.ped and S.there(v.ped) and (off or S.far(S.pos(v.ped), S.pos(S.me())) > 25) then walkAway() end
      return
    end
    if not E.cfg.collector or my.dunned == my.days or E.busy() or S.car(S.me()) then return end
    local old = false
    for _, b in ipairs(my.bills) do old = old or b.age >= 4 end
    if not old or E.owe() < 100 or S.hour() < 8 or S.hour() >= 21 or not S.mayCall() then return end
    S.called()
    my.dunned = my.days
    local at = S.pos(S.me())
    visit = {state = "asked", at = now}
    vh.emit("service_ask", {id = ID, from = "economy", kind = "collector", at = {x = at.x, y = at.y, z = at.z}, text = "Debt collector"})
  end
  M.visit = function() return visit end

  -- ---------------------------------------------------------------- the driving test with tasks
  local LIMIT = "_UNNAMED::_0x0E2EAF351DD42328"   -- the road's own limit in m/s, below 0 where it has none (as in Traffic rules)
  local WATCHED = {{"PLAYER::_0x1AD78A0216DC5A93", "a red light", 0}, {"PLAYER::_0x67F00F0822E9711A", "on the pavement", 2000}, {"PLAYER::_0x7BEA0023BBB4007C", "against the traffic", 3000}}
  local function ask(name, ...) local ok, v = pcall(n, name, ...); return ok and type(v) == "number" and v or nil end
  local lane = load(vh.read_file("lane.lua"), "=lane")()(vh, "economy")
  function M.mistakes(test, now)                  -- once a second: what the examiner writes down; nil, or why it is over
    test.wrong, test.seen, test.quiet = test.wrong or 0, test.seen or {}, test.quiet or {}
    local function wrong(text)
      test.wrong = test.wrong + 1
      vh.notify("Driving test: " .. text .. ". That is mistake " .. test.wrong .. " of 3")
    end
    local limit = ask(LIMIT, test.car, false)
    if limit and limit > 3 and test.speed > limit * 1.15 + 1 then
      test.over = (test.over or 0) + 1
      if test.over == 3 then wrong("too fast for this road") end
    else test.over = 0 end
    local player = ask("PLAYER::GET_PLAYER_INDEX")
    lane.look(test.car, now)
    for _, w in ipairs(WATCHED) do
      local ago = player and ask(w[1], player)    -- ms since it last happened: a small number means now
      if w[3] == 3000 and ago then                -- against the traffic: the lane has to say so, too (lane.lua)
        if ago < 0 or ago >= 1000 then lane.calm()
        elseif test.quiet[w[2]] and not lane.against(test.car, now) then ago = 1000 end
      end
      if not ago or ago < 0 or ago >= 1000 then test.quiet[w[2]], test.seen[w[2]] = true, nil
      elseif test.quiet[w[2]] then                -- a counter that never was quiet is not believed
        test.seen[w[2]] = test.seen[w[2]] or now
        local since = test.seen[w[2]]
        if since > 0 and now - since >= w[3] then test.seen[w[2]] = -1; wrong(w[2]) end
      end
    end
    if test.wrong >= 3 then return "failed, three mistakes" end
  end
  function M.parkingSpot(car)                     -- to the right of the lane, ahead of you
    if not vh.has("road_near") then return nil end
    local at, h = S.pos(car), n("ENTITY::GET_ENTITY_HEADING", car) or 0
    for _, far in ipairs({60, 90, 40, 130}) do
      local road, deg = vh.road_near({x = at.x - math.sin(h) * far, y = at.y + math.cos(h) * far, z = at.z})
      if road and S.far(road, at) > 20 and S.far(road, at) < 220 then
        local a = math.rad(deg or 0)
        return {x = road.x + math.cos(a) * 3.5, y = road.y + math.sin(a) * 3.5, z = road.z, a = a}
      end
    end
  end
  function M.parked(car, spot)                    -- on it, along the road, and still
    if S.far(S.pos(car), spot) > 4 or n("ENTITY::GET_ENTITY_SPEED", car) > 0.3 then return false end
    local off = math.abs(((n("ENTITY::GET_ENTITY_HEADING", car) or 0) - spot.a + math.pi / 2) % math.pi - math.pi / 2)
    return off < math.rad(25)
  end

  -- ---------------------------------------------------------------- the news and the shares
  local MOVES = {crime = {film = .012, food = -.010}, police = {tech = -.012, film = .008}, traffic = {rail = .018, port = -.010}, job = {food = .010, rail = .008}, sport = {film = .015}, people = {film = .010, tech = .010},
                 weather = {power = .020, port = -.020}, city = {rail = .008, power = .006}}
  local read, lines = {}, {}
  for i, text in ipairs(type(vh.store.get("news_read", nil)) == "table" and vh.store.get("news_read", nil) or {}) do      -- the same news moves nothing twice, also after a load
    if i <= 30 and type(text) == "string" then lines[#lines + 1], read[text] = text, true end
  end
  M.why = {}                                      -- share -> {text, till}: what moved it, for its page
  local function heard(text, kind, big)
    if not E.cfg.news or type(text) ~= "string" or not MOVES[kind] or read[text] then return end
    read[text] = true
    lines[#lines + 1] = text
    if #lines > 30 then read[table.remove(lines, 1)] = nil end
    vh.store.set("news_read", lines)
    local market = E.market()
    for id, by in pairs(MOVES[kind]) do
      local m = market[id]
      if m then
        m.price = m.price * (1 + by * (big and 2.5 or 1))
        m.hist[#m.hist] = math.floor(m.price * 100 + 0.5) / 100
        M.why[id] = {text = text:sub(1, 200), up = by > 0, till = vh.ticks() + 1800000}
      end
    end
    log("news: %s moves the shares", kind)
  end
  vh.on("headlines", function(_, v) if type(v) == "table" and type(v.list) == "table" then for _, h in ipairs(v.list) do if type(h) == "table" then heard(h.text, h.kind, false) end end end end)
  vh.on("news", function(_, v) if type(v) == "table" and v.big then heard(v.text, v.kind, true) end end)
  function M.moved(id) local w = M.why[id]; return w and vh.ticks() < w.till and w or nil end

  -- ---------------------------------------------------------------- the driving school (part Licence)
  local school, schoolAt = nil, -1e9
  vh.on("licence", function(_, v) if type(v) == "table" and type(v.kinds) == "table" then school, schoolAt = v, vh.ticks() end end)
  function M.school() return vh.ticks() - schoolAt < 25000 and school or nil end
  function M.points()                             -- what the car insurance looks at: the school counts them while it is there
    local s = M.school()
    return s and clamp(whole(tonumber(s.points) or 0), 0, 99) or E.my().points
  end

  -- ---------------------------------------------------------------- the day and the second
  function M.newDay()                             -- before the day's sums are set back
    local my = E.my()
    C.newDay()
    if W then W.day() end
    local known = 0
    for k in pairs(CLEAN) do known = known + my.src[k] end
    table.insert(my.proof, 1, known)
    my.proof[8] = nil
    my.srcWas = my.src
    my.src = {}
    for _, k in ipairs(KINDS) do my.src[k[1]] = 0 end
    my.src.less = 0
    if my.frozen < 1 then my.asked = nil end
    X.due(my.days)
    if my.ret and my.days - my.ret.day >= 7 then my.ret = nil end
    if my.days % 7 == 1 and my.days > 1 then newWeek() end
    if my.days % 7 == 0 and my.claims > 0 then
      my.claims = my.claims - 1
      if my.carInsured then E.mail("Car insurance: good news", "Another week is over. Your insurance costs " .. money(math.floor(M.premium() + 0.5)) .. " a week for each car now" .. (my.claims == 0 and ", as in the beginning." or "."), "bank", "insurance") end
    end
    putAside()
    goalReached()
    if G then G.newDay() end
    L.newDay()
  end
  -- Interest wants days that were lived: after 40 minutes of play since the last accounting it is the full one, before that a part of
  -- it. Who sleeps through a week gets older, not richer.
  local LIVED = 2400
  local lived = clamp(tonumber(vh.store.get("lived", LIVED)) or LIVED, 0, LIVED)
  local livedKept = lived                         -- the same: once a minute and at the end
  vh.every(10000, function()
    if lived < LIVED and not vh.paused() then lived = lived + 10 end
    if lived - livedKept >= 60 or lived < livedKept then livedKept = lived; vh.store.set("lived", lived) end
  end)
  vh.on_stop(function() vh.store.set("lived", lived); vh.store.set("claim_lived", claimLived) end)
  function M.lived()                              -- for this accounting; the next one counts from now on
    local part = lived / LIVED
    lived = 0
    vh.store.set("lived", 0)
    return part
  end
  function M.taxed(sum) E.my().week.tax = E.my().week.tax + sum end
  local nextLook = 0
  function M.tick(now)                            -- once a second, alive and in the world
    local my = E.my()
    local car = E.carOf()
    if car and E.drives(car) then
      local m = math.min(120, n("ENTITY::GET_ENTITY_SPEED", car) or 0)
      my.week.way, my.week.open = my.week.way + m, my.week.open + m
    end
    if G then G.tick(now) end
    L.tick(now)
    X.tick(now)
    C.tick(now)
    if now >= nextLook or visit then nextLook = now + 5000; collector(now) end
    if claim and (not S.there(claim.car) or S.far(S.pos(claim.car), S.pos(S.me())) > 60) then endClaim("you left, so nothing was claimed") end
  end
  vh.on("date_ask", function() local my = E.my(); if my and my.ret then S.date("return", "Last day for your tax return", S.day() + math.max(0, my.ret.day + 6 - my.days), S.hour()) end end)
  vh.on("player_spawned", function() visit, claim, told = nil, nil, {} X.stop() C.stop() L.still() end)
  vh.on_stop(function() endVisit() claim = nil X.stop() C.stop() L.stop() end)

  -- ---------------------------------------------------------------- payslips, for Documents
  vh.on("docs_ask", function()
    local my = E.my()
    if not my then return end
    local list = {}
    for i, s in ipairs(my.slips) do
      local tax = math.floor(s.sum * s.rate / 100)
      list[i] = {id = "slip" .. s.day .. s.from:sub(1, 20), group = "Work", name = "Payslip: " .. source(s.from), sub = "Day " .. s.day .. ", " .. money(s.sum), tone = "good", app = "economy.taxes", items = {
        {kind = "card", text = "Payslip", sub = source(s.from), right = "day " .. s.day, tone = "good", fields = {{"Last job", s.what}, {"Jobs", tostring(s.count)}, {"Pay", money(s.sum)}, {"Income tax, about", money(tax)}, {"Left", money(s.sum - tax)}}},
        {kind = "text", text = "It shows the bank and the tax office where your money comes from. Keep it."}}}
    end
    vh.emit("docs", {from = "economy.slips", list = list})
  end)

  X = load(vh.read_file("taxes.lua"), "=taxes")()(vh, S, E, M)
  C = load(vh.read_file("credit.lua"), "=credit")()(vh, S, E, M, X)
  M.X, M.C, M.minute = X, C, S.minute
  local doubts = vh.read_file and vh.read_file("suspicion.lua")
  if doubts then W = load(doubts, "=suspicion")()(vh, S, E) end
  M.W = W
  local text = vh.read_file and vh.read_file("glance.lua")
  if text then G = load(text, "=glance")()(vh, S, E, M) end
  M.G = G
  L = load(vh.read_file("ledger.lua"), "=ledger")()(vh, S, E, M, G, C)
  M.L = L
  return M
end
