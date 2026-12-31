-- Economy, fourth file: how your income is taxed, and the tax office as somebody who asks. Loaded by more.lua, which gives it E (what
-- main.lua shares) and M (its own functions).
--   how              once a day as before; employed: the tax comes off each wage at once; self-employed: you put it aside yourself and
--                    pay every seventh accounting
--   bands            8, 12, 18 and 24 % of a day's income in place of the one rate of the settings
--   an audit         three questions about last week: the wages, the drives for work, and the goods or the money nobody can explain. A
--                    receipt is there or it is not: payslips, the logbook ("logbook_ask" / "logbook" of the speedometer), the book of the
--                    days. On the phone, at a counter, or somebody comes. Nobody has to have a receipt for everything
-- The sums are asked for in dollars of the game and come as ordinary bills; nothing here reaches into the account.

return function(vh, S, E, M)
  local X = {}
  local money = E.money
  local function whole(v) return math.floor(tonumber(v) or 0) end
  local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
  local function log(...) vh.log("economy: " .. string.format(...)) end
  local OFFICE = "Leonida tax office"
  local BANDS = {{5000, 8}, {12000, 12}, {25000, 18}, {math.huge, 24}}      -- up to this much of a day's income, that rate
  local WEEK, ANSWER_DAYS = 7, 2                 -- accountings; days to answer an audit
  X.BANDS = BANDS
  function X.how() return E.cfg.how or 1 end
  function X.employed() return X.how() ~= 3 end

  function X.tax(income)                         -- dollars of a day's income
    if vh.better and vh.better.open and not vh.better.open("settled") then return 0 end      -- a start from the beginning: the tax office comes last
    if E.cfg.bands ~= true then return math.floor(income * E.cfg.tax / 100 + 0.5) end
    local sum, from = 0, 0
    for _, b in ipairs(BANDS) do
      if income > from then sum = sum + (math.min(income, b[1]) - from) * b[2] / 100 end
      from = b[1]
    end
    return math.floor(sum + 0.5)
  end
  function X.rate(income)                        -- what that is in per cent of all of it
    if E.cfg.bands ~= true then return E.cfg.tax end
    return income > 0 and math.floor(X.tax(income) * 100 / income + 0.5) or BANDS[1][2]
  end
  function X.refundRate()                        -- per cent of a cost that comes back: what your last assessment was taxed with
    local a = E.my().assessed[1]
    return E.cfg.bands == true and a and a.rate or X.rate(0)
  end
  function X.band(income) for _, b in ipairs(BANDS) do if income < b[1] then return b[2], b[1] end end end

  function X.fresh(my, s)
    local o = type(s.off) == "table" and s.off or {}
    my.off = {base = math.max(0, whole(o.base)), taken = math.max(0, whole(o.taken)), wait = math.max(0, whole(o.wait))}      -- held back from today's wages
    local l = type(s.later) == "table" and s.later or {}
    my.later = {sum = math.max(0, whole(l.sum)), income = math.max(0, whole(l.income)), days = math.max(0, whole(l.days))}      -- self-employed: owed at the end of the week
    local a = type(s.audit) == "table" and whole(s.audit.sum) > 0 and s.audit or nil
    my.audit = a and {sum = whole(a.sum), cheat = a.cheat ~= false, day = tonumber(a.day) and whole(a.day) or nil, km = whole(a.km), goods = whole(a.goods), odd = whole(a.odd), wages = whole(a.wages)} or nil
  end

  -- ---------------------------------------------------------------- employed: at once
  local heldAt = 0
  vh.on("income", function(_, v)
    local my = E.my()
    local sum = my and X.how() == 2 and type(v) == "table" and v.kind == "wage" and math.tointeger(tonumber(v.sum))
    if not sum or sum < 1 or sum > 2000000 then return end
    local o = my.off
    local before = X.tax(o.base)
    o.base = o.base + sum
    o.wait, heldAt = o.wait + X.tax(o.base) - before, vh.ticks() + 4000      -- the wage has to be in the wallet first
  end)
  function X.tick(now)
    local my = E.my()
    local o = my.off
    if o.wait < 1 or now < heldAt or E.busy() then return end
    local sum = o.wait
    o.wait, o.taken = 0, o.taken + sum
    E.extra(OFFICE, "Income tax, held back from your wages", sum)
  end

  -- ---------------------------------------------------------------- the accounting
  local function assess(income, tax, what)
    local my = E.my()
    table.insert(my.assessed, 1, {day = my.days, income = math.floor(income), rate = X.rate(income), tax = tax, what = what})
    my.assessed[4] = nil
  end
  function X.newDay(income)
    local my = E.my()
    local o, l = my.off, my.later
    local due = X.tax(income)
    local tax = math.max(due, o.taken + o.wait)      -- what was held back is not given back here: the tax return does that
    local rest = tax - o.taken - o.wait
    if o.wait > 0 then E.extra(OFFICE, "Income tax, held back from your wages", o.wait) end
    my.off = {base = 0, taken = 0, wait = 0}
    if X.how() == 3 then
      l.sum, l.income, l.days = l.sum + rest, l.income + math.floor(income), l.days + 1
      if tax > rest then M.taxed(tax - rest) end
      if l.days < WEEK then return end
    elseif l.sum < 1 then
      l.days = 0
      if tax < 1 then return end
      local text = tax > rest and "income tax, what the wages did not cover" or string.format("%d %% of $%d", X.rate(income), income)
      assess(income, tax, text)
      if rest > 0 then E.bill(OFFICE, text, rest) end
      return M.taxed(tax)
    else l.sum, l.income = l.sum + rest, l.income + math.floor(income) end      -- no longer self-employed: settled at once
    local sum, all = l.sum, l.income
    my.later = {sum = 0, income = 0, days = 0}
    if X.how() ~= 3 and tax > rest then M.taxed(tax - rest) end
    if sum < 1 then return end
    local text = string.format("income tax for the week, on $%d", all)
    assess(all, sum, text)
    my.assessed[1].rate = math.floor(sum * 100 / math.max(1, all) + 0.5)
    E.bill(OFFICE, text, sum)
    M.taxed(sum)
  end

  -- ---------------------------------------------------------------- an audit
  local book, bookAt                             -- the logbook as the speedometer tells it
  vh.on("logbook", function(_, v) if type(v) == "table" and tonumber(v.work) then book, bookAt = {work = tonumber(v.work), hand = tonumber(v.hand) or 0}, vh.ticks() end end)
  local tone = "relaxed"
  vh.on("tone", function(_, v) if type(v) == "table" and (v.value == "serious" or v.value == "strict" or v.value == "relaxed") then tone = v.value end end)
  function X.tone() return tone end

  local function odd()                           -- of the last seven days: what nobody can explain
    local sum = 0
    for i, d in ipairs(E.my().look and E.my().look.days or {}) do if i <= WEEK then sum = sum + (d.inn.none or 0) end end
    return sum
  end
  function X.audit(sum, cheat, km, goods)        -- the return was looked at, or it is your turn
    local my, wages = E.my(), 0
    for _, p in ipairs(my.slips) do if my.days - p.day <= WEEK then wages = wages + p.sum end end
    my.audit = {sum = math.max(1, math.floor(sum)), cheat = cheat, km = math.floor(km or 0), goods = math.floor(goods or 0), odd = odd(), wages = wages}
  end
  function X.mayAudit(sum, km, goods) if E.cfg.audits and tone == "strict" and sum >= 100 and math.random() < 0.25 then X.audit(sum, false, km, goods) end end
  local function settle(missing, lies)           -- how many of the three had no receipt, and how many stories were seen through
    local my = E.my()
    local a = my.audit
    if not a then return end
    my.audit = nil
    S.undate("audit")
    vh.emit("office_case_drop", {from = "economy", id = "audit"})
    local base = a.cheat and a.sum * 1.5 or math.max(100, a.sum * 0.5)
    local sum = math.floor(base * clamp(missing / 3 + lies * 0.25, 0, 1.5))
    if a.cheat and missing > 0 then sum = math.max(sum, a.sum + math.floor(a.sum * 0.25) * lies) end      -- what was too much comes back in any case
    log("audit: %s, %d without a receipt, %d lies, %d dollars", a.cheat and "rounded up" or "honest", missing, lies, sum)
    if lies > 0 then M.offence("tax fraud", a.cheat and 2 or 1, 70, math.max(50, math.floor(a.sum / 2))) end
    if sum < 1 then
      E.rate(5, "an audit without a finding")
      E.mail(OFFICE .. ": your audit", "We have seen what we wanted to see. Everything is in order. Thank you for your time.", "taxes")
      E.save()
      return "All in order. I wish everybody kept their papers like you."
    end
    E.bill(OFFICE, "tax return, set right", sum)
    E.mail(OFFICE .. ": your audit", "Not everything had a receipt. That is " .. money(sum) .. ". You can pay it in instalments if you ask for them.", "bank", "bills")
    return lies > 0 and "That was not true, and I have to pass it on. " .. money(sum) .. ", please." or "I cannot accept what has no receipt. That makes " .. money(sum) .. "."
  end
  local function questions()
    local my, a = E.my(), E.my().audit
    local list = {}
    local paid = false
    for _, p in ipairs(my.slips) do paid = paid or my.days - p.day <= WEEK end
    list[1] = {text = a.wages > 0 and "You earned " .. money(a.wages) .. " in wages. May I see a payslip?" or "You say there were no wages. Can you show me your bank papers?", ok = a.wages < 1 or paid, right = "Payslip"}
    local seen = book and vh.ticks() - bookAt < 60000 and book or nil
    list[2] = {text = "You drove " .. E.distance(a.km) .. " for your work. May I see the logbook?", ok = a.km < 1000 or not a.cheat and seen ~= nil and seen.hand <= seen.work * 0.4, right = "Logbook",
               why = a.cheat and "It does not say what you wrote" or not seen and "You have no logbook" or "Most of it is only your word"}
    if a.odd >= 1000 then list[3] = {text = money(a.odd) .. " came in, and nobody knows from where. What was that?", ok = false, why = "You have no receipt for it", right = "Receipt"}
    else
      local seen = M.L and M.L.goods(WEEK * 2, M.WORKSHOP)      -- last week's return is asked about this week; nil: no account book
      list[3] = {text = "And the goods for " .. money(a.goods) .. "?", ok = seen == nil or seen * 2 >= a.goods, right = "Receipts", why = "Your account book does not have them"}
    end
    return list
  end
  X.questions = questions
  local running = false
  function X.talk(who, ped, kind, over)          -- the three questions, one after the other; over(): it is done, or was broken off
    local my = E.my()
    local a = my and my.audit
    if not a or running then return false end
    vh.emit("logbook_ask", {days = WEEK})
    running = true
    local missing, lies = 0, 0
    local function finish(text) running = false; if over then over(text) end end
    local list
    local function ask(i)
      if E.my() ~= my or my.audit ~= a then return finish() end
      local q = list[i]
      if not q then
        local text = settle(missing, lies)
        if text then vh.notify(who .. ": " .. text) end
        return finish(text)
      end
      local id = vh.talk{ped = ped, name = who, side = "Question " .. i .. " of 3", text = q.text, seconds = 60, options = {
        {id = "show", text = "Here it is", right = q.right, why = not q.ok and (q.why or "You have none") or nil},
        {id = "none", text = "I do not have it any more"},
        {id = "story", text = "Make something up", danger = true, why = q.ok and "There is no need to" or nil}},
        on_answer = function(answer)
          if not answer then return finish() end      -- closed: it is asked another time
          if answer == "none" then missing = missing + 1
          elseif answer == "story" and math.random() >= 0.45 + (kind and 0.15 or 0) then missing, lies = missing + 1, lies + 1 end
          vh.after(300, function() ask(i + 1) end)
        end}
      if not id then finish() end
    end
    vh.after(1200, function() if E.my() == my and my.audit == a then list = questions(); ask(1) else finish() end end)
    return true
  end
  function X.due(day)                            -- once an accounting, with an audit open
    local my = E.my()
    local a = my.audit
    if not a then return end
    if not E.cfg.audits then                     -- as before: only a letter
      my.audit = nil
      if not a.cheat then return end
      E.bill(OFFICE, "tax return, set right", math.floor(a.sum * 1.5))
      E.mail(OFFICE .. ": we have looked at your return", "Some of your drives never took place. You pay the refund back, and half as much on top.", "bank", "bills")
      return M.offence("tax fraud", 2, 70, math.floor(a.sum / 2))
    end
    if not a.day then
      a.day = day
      E.mail(OFFICE .. ": we have three questions", "We are looking at your last tax return and would like to see three receipts. Answer on the phone or at a counter within two days. Without an answer we decide alone.", "taxes", "audit")
      S.date("audit", "Last day for the tax office", S.day() + ANSWER_DAYS, S.hour())
      X.tell()
    elseif day - a.day >= ANSWER_DAYS then
      E.mail(OFFICE .. ": you did not answer", "So we had to decide without you. Next time talk to us, it is nearly always cheaper.", "bank", "bills")
      settle(a.cheat and 3 or 1, a.cheat and 1 or 0)
    end
  end
  function X.auditPage()
    local my = E.my()
    local a = my.audit
    if not a or not a.day then return {title = "Audit", {kind = "text", text = "Nobody has a question."}} end
    local p = {title = "Audit", {kind = "head", text = "Three questions", right = money(a.sum), sub = "Answer until day " .. a.day + ANSWER_DAYS, tone = "warn"},
      {kind = "text", text = "They want a payslip, the logbook of your drives for work, and to know about goods or money without a name. The speedometer keeps the logbook."}}
    p[#p + 1] = {kind = "button", text = "Call the tax office now", why = running and "You are talking to them" or nil, on = function() X.talk("Tax office") end}
    p[#p + 1] = {kind = "text", tone = "quiet", text = "At the counter it is a person: a friendly word helps there."}
    return p
  end

  -- ---------------------------------------------------------------- at the counter of the tax office
  local function case(id, title, text, acts, due) vh.emit("office_case", {from = "economy", id = id, office = "tax", title = title, text = text, acts = acts, due = due}) end
  function X.tell()
    local my = E.my()
    if not my then return end
    if my.audit and my.audit.day then case("audit", "Your audit", "It is about your last tax return. I have three questions.", {{act = "talk", text = "Ask me"}}, my.audit.day + ANSWER_DAYS) else vh.emit("office_case_drop", {from = "economy", id = "audit"}) end
    if my.ret then case("return", "Your tax return", "You can file it here. " .. money(M.refund(false)) .. " would come back.", {{act = "file", text = "File it as it is", right = money(M.refund(false))}}, my.ret.day + 6)
    else vh.emit("office_case_drop", {from = "economy", id = "return"}) end
  end
  function X.did(v)                              -- something of ours was chosen at a counter -> what the clerk says, whether it worked
    if v.id == "audit" then
      local begun = X.talk(tostring(v.clerk or "Tax office"), nil, v.kind == true)
      return begun and "Then let us begin." or "Not now, please come back.", begun, begun      -- the third: the talk goes on by itself
    end
    if v.id == "return" and v.act == "file" then
      local my = E.my()
      if not my.ret then return "There is nothing open any more.", false end
      M.file(false)
      return my.ret and "That does not work just now. Try it again in a moment." or "Filed. The money is on its way.", my.ret == nil
    end
  end

  -- ---------------------------------------------------------------- to look at
  function X.rows(add)                           -- for the app Taxes
    local my = E.my()
    local how = X.how()
    if my.audit and my.audit.day then add({text = "The tax office has questions", sub = "Answer until day " .. my.audit.day + ANSWER_DAYS, right = "open", tone = "warn", open = "audit"}) end
    if E.cfg.bands == true then
      local income = M.taxable()
      local rate, to = X.band(income)
      add({text = "Your band today", sub = to < math.huge and "The next one begins at " .. money(to) or "The highest one", right = rate .. " %", tone = "quiet"})
    end
    if how == 2 then add({text = "Held back from your wages today", right = money(my.off.taken + my.off.wait), tone = "quiet"})
    elseif how == 3 or my.later.sum > 0 then
      local left = math.max(1, WEEK - my.later.days)
      add({text = "Put this much aside", sub = "Self-employed: " .. (left == 1 and "due with the next accounting" or "due in " .. left .. " accountings"), right = money(my.later.sum + X.tax(M.taxable())), tone = "warn"})
    end
  end
  function X.stop() running = false end
  return X
end
