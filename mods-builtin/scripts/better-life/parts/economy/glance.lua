-- Economy, third file: the money at a glance. Loaded by more.lua, which gives it E (what main.lua shares) and M (its own functions).
--   the book of the days    eight days of what came in by where it is from, and what went out by what it was for. Told by the events
--                           "income", "expense" and "bill"; what nobody told of has the name the account book of the menu gives it, and
--                           what is not in there either is "Shopping and the rest" or "Unexplained"
--   an hour of work         what each job brought lately, from "job_over" {pay, minutes}; without it the $4,000 of the first jobs
--   the next goal           "money_goal_ask" is answered by "money_goal" {from, text, sum} (Home and sleep, Car trade, Small businesses);
--                           each is told in hours of your own work
--   the budget              a sum a day you set yourself for what you buy: a word at four fifths and one when it is used up, no fine.
--                           Seven days within it lift the credit score by ten points
--   several trades a day    5 % of the day's wages for the second, third and fourth trade, $1,000 at most. Not with the balance as before
--   a letter each week      what came, what went, the best job
-- All of it is kept in the character's own store (my.look), nothing here touches the wallet; the bonus comes by a transfer.

return function(vh, S, E, M)
  local G = {}
  local money = E.money
  local function whole(v) return math.floor(tonumber(v) or 0) end
  local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
  local DAYS, KEEP = 7, 12                        -- days back beside today; sources and jobs remembered at most
  local BUDGET = {0, 250, 500, 1000, 2000, 3500, 5000, 10000}
  local MORE, FURTHER, MOST = 0.05, 3, 1000      -- a further trade, how many of them count, dollars at most
  G.BUDGET = BUDGET

  -- ---------------------------------------------------------------- what the money was for
  -- free: what you choose to buy, that is what the budget counts. A home, a shop, a bill, a tax and your savings are no shopping.
  local PURPOSES = {{"living", "Living costs"}, {"home", "Homes"}, {"car", "Cars", free = true}, {"food", "Food and drink", free = true}, {"fun", "Going out", free = true}, {"people", "People and animals", free = true},
                    {"way", "Getting around", free = true}, {"health", "Health"}, {"law", "Fines and lawyers"}, {"tax", "Taxes and fees"}, {"firm", "Your business"}, {"dark", "Under the table", free = true}, {"lost", "Stolen from you"}, {"shop", "Shopping and the rest", free = true}}
  local NAME, FREE = {}, {}
  for _, p in ipairs(PURPOSES) do NAME[p[1]], FREE[p[1]] = p[2], p.free end
  local OF = {home = "home", ["car-trade"] = "car", ["car-care"] = "car", market = "shop", needs = "food", ["night-out"] = "fun", conversations = "people", friends = "people", partner = "people", crew = "people", pet = "people",
              rides = "way", ["city-services"] = "way", hospital = "health", injuries = "health", court = "law", ["traffic-law"] = "law", ["traffic-stop"] = "law", prison = "law", ["police-supremacy"] = "law", licence = "law", hardcore = "law",
              business = "firm", taxi = "firm", courier = "firm", ["city-jobs"] = "firm", ["city-careers"] = "firm", ["air-service"] = "firm", harbour = "firm", work = "firm", backroom = "dark", ["big-jobs"] = "dark", outdoors = "fun", ["street-race"] = "fun",
              ["speed-records"] = "fun", phone = "shop", ["street-life"] = "people", ["city-traffic"] = "law", ["photo-mode"] = "fun"}
  local BILLS = {["Living costs"] = "living", Landlord = "living", ["Leonida Power"] = "living", ["City water"] = "living", ["Health insurance"] = "health", ["Car insurance"] = "car", ["Motor vehicle office"] = "car", ["Leonida tax office"] = "tax",
                 County = "tax", Bank = "tax", Lawyer = "law", Police = "law", Crew = "people", ["Leonida Homes"] = "home", ["Car care"] = "car", ["Trade office"] = "firm", ["Storm repairs"] = "home"}
  local BY_KIND = {medical = "health", fine = "law", wage = "people", car = "car", instalment = "car", damage = "home"}
  function G.name(id) return NAME[id] end

  -- ---------------------------------------------------------------- the book of the days
  local function empty() return {inn = {}, out = {}, trades = {}, wage = 0} end
  local function sums(t)
    local out, c = {}, 0
    for k, v in pairs(type(t) == "table" and t or {}) do
      if c < 40 and type(k) == "string" and whole(v) > 0 then out[k:sub(1, 30)], c = whole(v), c + 1 end
    end
    return out
  end
  local pool, poolTill = 0, 0                     -- told by "expense", not seen in the wallet yet
  local lately, latelyTill = {}, 0                -- the other way round: gone from the wallet, not explained yet: {{what it was put under, sum, the mod if known}, ...}
  local due = {}                                  -- told by "expense", not in the account book yet: mod -> {sum, till}
  function G.fresh(my, s)                         -- out of what was saved; an older store has none of it
    local old = type(s.look) == "table" and s.look or {}
    local look = {days = {}, jobs = {}, budget = clamp(whole(old.budget), 1, #BUDGET), row = clamp(whole(old.row), 0, 7), due = clamp(whole(old.due), 0, MOST), said = whole(old.said)}
    for i, d in ipairs(type(old.days) == "table" and old.days or {}) do
      if i <= DAYS + 1 and type(d) == "table" then look.days[i] = {inn = sums(d.inn), out = sums(d.out), trades = sums(d.trades), wage = math.max(0, whole(d.wage))} end
    end
    if #look.days == 0 then look.days[1] = empty() end
    local c = 0
    for id, j in pairs(type(old.jobs) == "table" and old.jobs or {}) do
      if c < KEEP and type(id) == "string" and type(j) == "table" and (tonumber(j.m) or 0) > 0 then look.jobs[id], c = {s = math.max(0, tonumber(j.s) or 0), m = tonumber(j.m)}, c + 1 end
    end
    my.look = look
    pool, lately, due = 0, {}, {}
  end
  local function look() local my = E.my(); if my and not my.look then G.fresh(my, {}) end return my and my.look end
  local function today() local l = look(); return l and l.days[1] end
  local nextLook

  function G.income(from, sum, kind)
    local d = today()
    if not d then return end
    local id = kind == "none" and "none" or from
    d.inn[id] = math.max(0, (d.inn[id] or 0) + sum)      -- below 0: it was told, and never came
    if d.inn[id] == 0 then d.inn[id] = nil end
    if kind == "wage" then d.wage = math.max(0, d.wage + sum) end
  end
  function G.expense(from, sum, kind, free)       -- free: told as "untaxed" too, so the wallet never shows it as spending
    local d = today()
    if not d then return end
    local id = NAME[kind] and kind or OF[from] or "shop"
    d.out[id] = (d.out[id] or 0) + sum
    if not free then
      local seen = 0
      for pass = 1, 2 do                          -- what this mod booked first, then what nobody did
        for _, x in ipairs(vh.ticks() <= latelyTill and lately or {}) do
          local part = x[3] == (pass == 1 and from or nil) and math.min(x[2], sum - seen, d.out[x[1]] or 0) or 0
          if part > 0 then
            x[2], seen, d.out[x[1]] = x[2] - part, seen + part, d.out[x[1]] - part
            if d.out[x[1]] < 1 then d.out[x[1]] = nil end
          end
        end
      end
      local rest = M.L and M.L.on and sum > seen and math.abs(M.L.named(from, -(sum - seen))) or 0
      if rest > 0 then due[from] = {(due[from] and vh.ticks() <= due[from][2] and due[from][1] or 0) + rest, vh.ticks() + 45000} end
      pool, poolTill = (vh.ticks() <= poolTill and pool or 0) + sum - seen, vh.ticks() + 45000
    end
    G.budgetLook()
  end
  function G.booked(from, sum)                    -- the account book: a mod paid SUM -> what of it no expense told before names
    local t = due[from]
    local part = t and vh.ticks() <= t[2] and math.min(t[1], sum) or 0
    if part > 0 then t[1] = t[1] - part end
    return sum - part
  end
  function G.went(sum)                            -- the wallet and the account together got smaller by that
    local d = today()
    if not d then return end
    if vh.ticks() > poolTill then pool = 0 end
    local part = math.min(pool, sum)
    pool, sum = pool - part, sum - part
    if sum > 0 then
      if vh.ticks() > latelyTill or #lately > 20 then lately = {} end
      local function under(id, part, mod) d.out[id] = (d.out[id] or 0) + part; lately[#lately + 1] = {id, part, mod} end
      local list = {}
      if M.L then list, sum = M.L.take(-sum) end      -- the account book knows which mod it was
      for _, x in ipairs(list) do under(OF[x[1]] or "shop", x[2], x[1]) end
      if sum ~= 0 then under("shop", math.abs(sum)) end
      latelyTill = vh.ticks() + 5000
      nextLook = vh.ticks() + 3000                -- a word about the budget waits until it is clear what it was
    end
  end
  function G.paid(b, sum)                         -- a part of a bill, or a fee at once
    local d = today()
    if not d or sum < 1 then return end
    local id = BY_KIND[b.kind] or BILLS[b.from] or "law"
    d.out[id] = (d.out[id] or 0) + sum
  end
  local function total(t) local sum = 0; for _, v in pairs(t) do sum = sum + v end return sum end
  local function list(which, from, to)            -- {id, sum}, the largest first
    local l, by, out = look(), {}, {}
    if not l then return out, 0 end
    for i = from, to do for k, v in pairs(l.days[i] and l.days[i][which] or {}) do by[k] = (by[k] or 0) + v end end
    for k, v in pairs(by) do out[#out + 1] = {k, v} end
    table.sort(out, function(a, b) return a[2] ~= b[2] and a[2] > b[2] or a[2] == b[2] and a[1] < b[1] end)
    return out, total(by)
  end
  G.list = list

  -- ---------------------------------------------------------------- an hour of work
  function G.job(from, pay, minutes, good)
    local l = look()
    if not l then return end
    if good and pay > 0 then l.days[1].trades[from] = (l.days[1].trades[from] or 0) + 1 end
    if minutes <= 0 then return end
    local j = l.jobs[from]
    if not j then
      local c, least = 0, nil
      for id, x in pairs(l.jobs) do c = c + 1; if not least or x.m < l.jobs[least].m then least = id end end
      if c >= KEEP then l.jobs[least] = nil end
      j = {s = 0, m = 0}
      l.jobs[from] = j
    end
    j.s, j.m = j.s + pay, j.m + minutes
    if j.m > 240 then j.s, j.m = j.s / 2, j.m / 2 end      -- the last hours count most
  end
  function G.jobs()                               -- {id, dollars an hour}, the best first; ten minutes of it at least
    local l, out = look(), {}
    for id, j in pairs(l and l.jobs or {}) do if j.m >= 10 then out[#out + 1] = {id, j.s / j.m * 60} end end
    table.sort(out, function(a, b) return a[2] > b[2] end)
    return out
  end
  function G.rate()                               -- of all jobs together; true when it is your own
    local l, s, m = look(), 0, 0
    for _, j in pairs(l and l.jobs or {}) do s, m = s + j.s, m + j.m end
    if m >= 30 and s > 0 then return s / m * 60, true end
    return M.START * (M.mode().wage or 1), false
  end
  function G.hours(sum)                           -- in words
    local h = sum / math.max(1, (G.rate()))
    if h < 0.25 then return "a few minutes of work" end
    if h < 0.75 then return "half an hour of work" end
    if h < 1.5 then return "about an hour of work" end
    return "about " .. math.floor(h + 0.5) .. " hours of work"
  end

  -- ---------------------------------------------------------------- goals
  local goals, askAt = {}, -1e9                  -- from -> {text, sum, at}
  vh.on("money_goal", function(_, v)
    if type(v) == "table" and type(v.from) == "string" and type(v.text) == "string" and whole(v.sum) > 0 then goals[v.from] = {text = v.text:sub(1, 60), sum = whole(v.sum), at = vh.ticks()} end
  end)
  local function ask() if vh.ticks() - askAt > 10000 then askAt = vh.ticks(); vh.emit("money_goal_ask", {from = "economy"}) end end
  function G.have() local my = E.my(); return (vh.cash() or 0) + (vh.has("bank") and vh.bank() or 0) + (my and my.put.savings or 0) end
  function G.goals()                              -- {text, sum}, the cheapest first
    local out = {}
    for from, g in pairs(goals) do if vh.ticks() - g.at < 60000 then out[#out + 1] = {g.text, g.sum} else goals[from] = nil end end
    local sum = M.goal and M.goal() or 0
    if sum > 0 then out[#out + 1] = {"Your savings goal", sum, E.my().put.savings} end
    table.sort(out, function(a, b) return a[2] < b[2] end)
    return out
  end

  -- ---------------------------------------------------------------- the budget
  function G.spent() local sum = 0; for k, v in pairs(today() and today().out or {}) do if FREE[k] then sum = sum + v end end return sum end
  function G.budget() local l = look(); return l and BUDGET[l.budget] or 0 end
  function G.budgetLook()
    local l, most = look(), G.budget()
    if most < 1 then return end
    local sum = G.spent()
    local step = sum >= most and 2 or sum >= most * 0.8 and 1 or 0
    if step <= l.said then return end
    l.said = step
    vh.note{kind = "info", title = "Bank", text = step == 2 and "Your budget for today is used up: " .. money(sum) .. " of " .. money(most) or "Four fifths of your budget for today are spent: " .. money(sum) .. " of " .. money(most)}
  end
  local function budgetDay()
    local l, my, most = look(), E.my(), G.budget()
    l.said = 0
    if most < 1 then l.row = 0 return end
    if G.spent() > most then l.row = 0 return end
    l.row = l.row + 1
    if l.row < 7 then return end
    l.row = 0
    my.score = clamp(my.score + 10, 300, 850)
    E.mail("Bank: a week within your budget", "Seven days in a row you kept to what you had planned. That lifts your credit score by ten points, it is " .. my.score .. " now.", "bank", "glance")
  end

  -- ---------------------------------------------------------------- several trades in a day
  local function trades() local c = 0; for _ in pairs(today() and today().trades or {}) do c = c + 1 end return c end
  G.trades = trades
  function G.bonus()                              -- what the day would bring as it stands
    if E.cfg.trades == false or not M.mode().wage then return 0 end
    return math.floor(math.min(MOST, (today() and today().wage or 0) * MORE * clamp(trades() - 1, 0, FURTHER)))
  end
  E.ARRIVED.trades = function(_, got, amount)
    local l = look()
    if got < amount then l.due = clamp(l.due + amount - got, 0, MOST) end
    if got < 1 then return end
    G.income("trades", got, "prize")
    E.book("several trades in a day: " .. money(got))
    vh.note{kind = "receipt", title = "Trade office", text = "For somebody who can do more than one thing", amount = "+ " .. money(got)}
  end
  local nextTry = 0
  function G.tick(now)
    local l = look()
    if l and nextLook and now >= nextLook then nextLook = nil; G.budgetLook() end
    if not l or l.due < 1 or now < nextTry then return end
    nextTry = now + 20000
    local sum = l.due
    if E.my().frozen > 0 or E.transfer(false, sum, {kind = "trades"}) then return end
    l.due = 0
  end

  -- ---------------------------------------------------------------- a new day, a new week
  local function letter()
    local came, inn = list("inn", 1, DAYS)
    local went, out = list("out", 1, DAYS)
    if inn + out < 1 then return end
    local jobs = G.jobs()
    local text = "Seven days: " .. money(inn) .. " came in, " .. money(out) .. " went out."
    if came[1] then text = text .. " Most of it came from: " .. G.from(came[1][1]) .. "." end
    if went[1] then text = text .. " Most of it went for: " .. NAME[went[1][1]]:lower() .. "." end
    if jobs[1] then text = text .. " Your best job brought " .. money(jobs[1][2]) .. " an hour: " .. M.source(jobs[1][1]) .. "." end
    E.mail("Bank: your week", text, "bank", "glance")
  end
  function G.from(id) return id == "none" and "Unexplained" or id == "trades" and "Several trades in a day" or M.source(id) end
  function G.newDay()
    local l, my = look(), E.my()
    local bonus = G.bonus()
    if bonus > 0 then l.due = clamp(l.due + bonus, 0, MOST) end
    budgetDay()
    if my.days % 7 == 0 and E.cfg.week ~= false then letter() end
    table.insert(l.days, 1, empty())
    l.days[DAYS + 2] = nil
  end

  -- ---------------------------------------------------------------- to look at
  local function rows(p, title, items, all, name, tone)
    p[#p + 1] = {kind = "section", text = title}
    if #items == 0 then p[#p + 1] = {kind = "text", text = "Nothing yet."} end
    local rest = 0
    for i, x in ipairs(items) do
      if i <= 4 then p[#p + 1] = {kind = "bar", text = name(x[1]), right = money(x[2]), value = clamp(x[2] / math.max(1, all), 0, 1), tone = tone(x[1])} else rest = rest + x[2] end
    end
    if rest > 0 then p[#p + 1] = {text = "All the others", right = money(rest), tone = "quiet"} end
  end
  local week = false                              -- the page shows today, or today and the six days before
  function G.page()
    ask()
    local l = look()
    local function add(...) for _, i in ipairs({...}) do l.p[#l.p + 1] = i end end
    local p = {title = "Money at a glance"}
    l = {p = p}
    local to = week and DAYS or 1
    local came, inn = list("inn", 1, to)
    local went, out = list("out", 1, to)
    add({kind = "head", text = week and "These seven days" or "Today", right = (inn >= out and "+ " or "- ") .. money(math.abs(inn - out)), tone = inn >= out and "good" or "bad", sub = "In " .. money(inn) .. ", out " .. money(out)},
        {kind = "step", text = "Show", right = week and "seven days" or "today", on = function() week = not week end})
    rows(p, "Where it came from", came, inn, G.from, function(id) return (id == "none" or id == "backroom" or id == "big-jobs") and "warn" or "good" end)
    rows(p, "What it was for", went, out, G.name, function() return "warn" end)
    add({kind = "section", text = "What an hour of work brings"})
    local jobs = G.jobs()
    for i = 1, math.min(4, #jobs) do add({text = M.source(jobs[i][1]), right = money(jobs[i][2]), tone = i == 1 and "good" or "quiet"}) end
    if #jobs == 0 then add({kind = "text", text = "Not measured yet: the first jobs bring about " .. money((G.rate())) .. " an hour."}) end
    add({kind = "section", text = "The next goal"})
    local have, shown = G.have(), 0
    for _, g in ipairs(G.goals()) do
      if shown < 3 then
        shown = shown + 1
        local mine = g[3] or have
        add({kind = "bar", text = g[1], right = money(g[2]), sub = mine >= g[2] and "You have the money" or G.hours(g[2] - mine) .. " to go", value = clamp(mine / g[2], 0, 1), tone = mine >= g[2] and "good" or "warn"})
      end
    end
    if shown == 0 then add({text = "Choose one in your household", open = "house"}) end
    local most, sum = G.budget(), G.spent()
    add({kind = "section", text = "Your budget"},
        {kind = "step", text = "To spend in a day", sub = "Only what you buy", right = most > 0 and money(most) or "none", on = function(dir) local s = look(); s.budget, s.said, s.row = (s.budget - 1 + dir) % #BUDGET + 1, 0, 0; E.save() end})
    add({kind = "text", text = "Bills, taxes, homes and firms do not count."})
    if most > 0 then add({kind = "bar", text = "Spent today", right = money(sum) .. " of " .. money(most), value = clamp(sum / most, 0, 1), tone = sum >= most and "bad" or sum >= most * 0.8 and "warn" or "good"}) end
    if M.mode().wage and E.cfg.trades ~= false then
      add({text = "Several trades in a day", sub = trades() < 2 and "From the second one on, 5 % on top of the day's wages for each" or trades() .. " today, paid at the end of the day", right = "+ " .. money(G.bonus()), tone = trades() > 1 and "good" or "quiet"})
    end
    return p
  end
  local function line(which, name)                -- for the menu: the three largest of today
    local items = list(which, 1, 1)
    local out = {}
    for i = 1, math.min(3, #items) do out[i] = name(items[i][1]) .. " " .. money(items[i][2]) end
    return #out > 0 and table.concat(out, ", ") or "nothing yet"
  end
  function G.menu(page)
    page:section("Today and this week")
    page:status("Today", function() local _, a = list("inn", 1, 1); local _, b = list("out", 1, 1); return "in " .. money(a) .. ", out " .. money(b) end)
    page:status("Seven days", function() local _, a = list("inn", 1, DAYS); local _, b = list("out", 1, DAYS); return "in " .. money(a) .. ", out " .. money(b) end)
    page:status("It came from", function() return line("inn", G.from) end)
    page:status("It was for", function() return line("out", G.name) end)
    page:section("What an hour of work brings")
    for i = 1, 3 do page:status(i == 1 and "Best job" or i == 2 and "Second" or "Third", function() local j = G.jobs()[i]; return j and M.source(j[1]) .. ", " .. money(j[2]) or "not measured yet" end) end
    page:section("The next goal")
    for i = 1, 2 do
      page:status(i == 1 and "The nearest" or "After it", function()
        ask()
        local g = G.goals()[i]
        if not g then return "-" end
        local mine = g[3] or G.have()
        return g[1] .. ", " .. money(g[2]) .. ": " .. (mine >= g[2] and "you have the money" or G.hours(g[2] - mine) .. " to go")
      end)
    end
    page:section("Your budget and your trades")
    page:status("Spent of your budget", function() local most = G.budget(); return most > 0 and money(G.spent()) .. " of " .. money(most) or "no budget set" end)
    page:action("Change the budget for a day", function() local l = look(); if l then l.budget, l.said, l.row = l.budget % #BUDGET + 1, 0, 0; E.save(); vh.notify("Budget: " .. (G.budget() > 0 and money(G.budget()) .. " a day" or "none")) end end)
    page:help("For what you buy. A word at four fifths and one when it is used up, nothing else happens. Seven days within it lift your credit score.")
    page:status("Trades today", function() return trades() .. (G.bonus() > 0 and ", " .. money(G.bonus()) .. " on top at the end of the day" or "") end)
  end
  return G
end
