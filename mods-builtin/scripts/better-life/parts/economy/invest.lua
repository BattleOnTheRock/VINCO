-- The app Invest of Economy: savings and funds, fixed deposits, shares. A file of its own since 0.8.0, main.lua has room for 200 locals
-- and no more. main.lua hands over what it works with (E) and gets the view of the app back. What arrives from the account goes through
-- ARRIVED[kind], as everywhere in the part.
return function(vh, E)
local own, market, news, kept = E.my, E.market, E.more, E.receipts     -- asked each time: the character and the prices change
local ARRIVED, AMOUNTS, FUNDS, TERMS, STOCKS, WAIT = E.ARRIVED, E.AMOUNTS, E.FUNDS, E.TERMS, E.STOCKS, E.WAIT
local money, percent, account, fromAccount, transfer, invested, mine, paidIn = E.money, E.percent, E.account, E.fromAccount, E.transfer, E.invested, E.mine, E.paidIn
local owe, save, book, contract, add, step, frozenRow = E.owe, E.save, E.book, E.contract, E.add, E.step, E.frozenRow

local pick = {amount = 3, days = 1, source = 1}
local SOURCES, SHARE = {"Wallet", "Account"}, {}
for i, a in ipairs(AMOUNTS) do SHARE[i] = money(a) end
function ARRIVED.fund(w, got)                     -- into a fund, a fixed deposit, a share: only what came through
  if got < 1 then return vh.notify("Invest: the transfer did not go through") end
  own().put[w.id] = own().put[w.id] + got
  if kept() then kept().bought("fund", got, w.name, {id = w.id, sum = got}) end
  book(w.name .. ": " .. money(got) .. " paid in")
  vh.notify("Invest: " .. money(got) .. " in " .. w.name)
end
function ARRIVED.term(w, got)
  if got < 1 then return vh.notify("Invest: the transfer did not go through") end
  own().termNo = own().termNo + 1
  own().terms[#own().terms + 1] = {amount = got, now = got, days = w.days, rate = w.rate, no = own().termNo}
  if kept() then kept().bought("term", got, "Fixed deposit", {no = own().termNo}) end
  contract("term" .. own().termNo, "Bank", "your fixed deposit", string.format("%s for %d days at %.1f %% a day.", money(got), w.days, w.rate * 100))
  book("fixed deposit: " .. money(got) .. " for " .. w.days .. " days")
  vh.notify("Invest: " .. money(got) .. " in " .. w.name)
end
function ARRIVED.share(w, got)
  if got < 1 then return vh.notify("Invest: the transfer did not go through") end
  local h = own().stock[w.id] or {count = 0, paid = 0}
  h.count, h.paid = h.count + got / w.price, h.paid + got    -- the price of the moment you bought
  own().stock[w.id] = h
  if kept() then kept().bought("share", got, w.name, {id = w.id, count = got / w.price, paid = got}) end
  book(w.name .. ": " .. money(got) .. " bought")
  vh.notify("Invest: " .. money(got) .. " in " .. w.name)
end
local function sold(w, got)
  if got < 1 then return vh.notify("Invest: the transfer did not go through, nothing was sold") end
  book(w.name .. ": " .. money(got) .. " to the account")
  vh.notify("Invest: " .. money(got) .. " from " .. w.name .. " is in your account")
end
function ARRIVED.fundOut(w, got, amount)          -- and out of them: what did not arrive goes back
  own().put[w.id] = own().put[w.id] + amount - got
  if kept() then kept().sold("fund", got, w.name, {id = w.id, sum = -got}) end
  sold(w, got)
end
function ARRIVED.shareOut(w, got, amount)
  if got < amount then
    local k, back = own().stock[w.id] or {count = 0, paid = 0}, (amount - got) / amount
    k.count, k.paid = k.count + w.count * back, k.paid + w.paid * back
    own().stock[w.id] = k
  end
  if kept() then kept().sold("share", got, w.name, {id = w.id, count = -w.count * got / amount, paid = -w.paid * got / amount}) end
  sold(w, got)
end
local function put(amount, what)                  -- money into something: from the wallet or the account
  if own().frozen > 0 then return vh.notify("Bank: frozen for " .. own().frozen .. " more days") end
  if owe() > 0 then return vh.notify("Bank: pay your open bills first") end
  if pick.source == 2 then
    local why = fromAccount(amount, what)
    return vh.notify(why and "Invest: " .. why or "Invest: " .. money(amount) .. " is on its way")
  end
  local ok, why = vh.cash_take(amount, what.name)
  if not ok then return vh.notify("Invest: not paid in - " .. tostring(why)) end
  mine(-amount)
  ARRIVED[what.kind](what, amount, amount)
  paidIn(amount)
  save()
end
local function toAccount(amount, what, take)      -- and out of it: always to the account; TAKE removes it once the bank has agreed
  if own().frozen > 0 then return vh.notify("Bank: frozen for " .. own().frozen .. " more days") end
  local why = transfer(false, amount, what)
  if why then return vh.notify("Invest: " .. why) end
  take()
  save()
end
local function buyStock(s, amount) put(amount, {kind = "share", id = s.id, name = s.name, price = market()[s.id].price}) end
local function sellStock(s, share)
  local h = own().stock[s.id]
  if not h then return end
  share = math.min(share, 2000000 / (h.count * market()[s.id].price))     -- the bank moves no more at a time, the rest stays yours
  local count, paid = h.count * share, h.paid * share
  local amount = math.floor(count * market()[s.id].price + 1e-6)
  if amount < 1 then return vh.notify("Invest: that is worth less than a dollar") end
  toAccount(amount, {kind = "shareOut", id = s.id, name = s.name, count = count, paid = paid}, function()
    h.count, h.paid = h.count - count, h.paid - paid
    if share == 1 then own().stock[s.id] = nil end
  end)
end
local function putRows(p)
  return add(p, step("How much", SHARE, pick.amount, function(i) pick.amount = i end), step("From", SOURCES, pick.source, function(i) pick.source = i end))
end
return function(path)
  if not own() then return {title = "Invest", WAIT} end
  local kind, id = path:match("^(%a+):(%a+)$")
  local amount = AMOUNTS[pick.amount]
  if kind == "stock" then
    for _, s in ipairs(STOCKS) do if s.id == id then
      local m, h = market()[id], own().stock[id]
      local first = m.hist[1] or m.price
      local p = {title = s.name, {kind = "chart", text = s.info, right = string.format("$%.2f", m.price), points = m.hist, tone = m.price >= first and "good" or "bad"}}
      if h then
        local worth = h.count * m.price
        add(p, {text = "Yours", sub = string.format("%.2f shares, bought for %s", h.count, money(h.paid)), right = money(worth), tone = worth >= h.paid and "good" or "bad"})
      end
      local by = news() and news().moved(id)
      if by then add(p, {kind = "text", tone = by.up and "good" or "bad", text = "In the news: " .. by.text}) end
      putRows(p)
      add(p, {kind = "button", text = "Buy", confirm = "Buy " .. s.name .. " for " .. money(amount) .. "?", on = function() buyStock(s, amount) end})
      if h then
        add(p, {text = "Sell half", right = money(h.count * m.price / 2), confirm = "Sell half of your " .. s.name .. "?", on = function() sellStock(s, 0.5) end},
               {text = "Sell all", right = money(h.count * m.price), confirm = "Sell all of your " .. s.name .. "?", on = function() sellStock(s, 1) end})
      end
      return p
    end end
  end
  if kind == "fund" then
    for i, f in ipairs(FUNDS) do if f.id == id then
      local have = own().put[id]
      local p = putRows({title = f.name, {kind = "head", text = f.info, right = money(have)}})
      local out = math.floor(math.min(have, amount))
      return add(p, {kind = "button", text = "Pay in", confirm = "Put " .. money(amount) .. " into " .. f.name .. "?", on = function()
        put(amount, {kind = "fund", id = id, name = f.name})
      end}, {text = "Pay out to the account", right = money(out), why = out < 1 and "There is nothing in it" or nil, confirm = "Pay out " .. money(out) .. "?", on = function()
        if own().put[id] < out then return vh.notify("Invest: there is less in it now, look again") end
        toAccount(out, {kind = "fundOut", id = id, name = f.name}, function() own().put[id] = own().put[id] - out end)
      end})
    end end
  end
  if path == "terms" then
    local p = {title = "Fixed deposits", {kind = "text", text = "Money you cannot touch for some days, for more interest. When the time is up it goes to your savings. Taken out early it loses the interest."}}
    for _, t in ipairs(own().terms) do
      add(p, {text = money(t.amount), sub = string.format("%.1f %% a day, now %s", t.rate * 100, money(t.now)), right = t.days == 1 and "tomorrow" or t.days .. " days",
              confirm = "Take it out now, without the interest?", danger = true, on = function()
        local at
        for k, x in ipairs(own().terms) do if x == t then at = k end end
        if not at then return vh.notify("Invest: this deposit is already in your savings") end
        table.remove(own().terms, at)
        own().signed["term" .. t.no] = nil
        own().put.savings = own().put.savings + t.amount
        book("fixed deposit ended early: " .. money(t.amount) .. " to your savings")
        save()
      end})
    end
    local names = {}
    for i, t in ipairs(TERMS) do names[i] = t.days .. " days" end
    local t = TERMS[pick.days]
    putRows(add(p, {kind = "section", text = "A new one"}, step("For how long", names, pick.days, function(i) pick.days = i end, string.format("%.1f %% a day", t.rate * 100))))
    return add(p, {kind = "button", text = "Pay in", why = #own().terms >= 6 and "Six at a time" or nil,
      confirm = string.format("%s for %d days at %.1f %% a day? You get %s.", money(amount), t.days, t.rate * 100, money(amount * (1 + t.rate) ^ t.days)),
      on = function() put(amount, {kind = "term", name = "a fixed deposit", days = t.days, rate = t.rate}) end})
  end
  local terms = 0
  for _, t in ipairs(own().terms) do terms = terms + t.now end
  local p = {title = "Invest", {kind = "head", text = "All of it", right = money(invested()), sub = "Account " .. money(account()) .. ", wallet " .. money(vh.cash())}}
  frozenRow(p)
  add(p, {kind = "section", text = "Deposits"})
  if news() then add(p, {kind = "text", tone = "quiet", text = "Interest is for days you played: 40 minutes make a whole one. Sleeping through a week brings none."}) end
  for _, f in ipairs(FUNDS) do add(p, {text = f.name, sub = f.info, right = money(own().put[f.id]), open = "fund:" .. f.id}) end
  add(p, {text = "Fixed deposits", sub = "More interest, but it is locked", right = money(terms), open = "terms"}, {kind = "section", text = "Shares"})
  for _, s in ipairs(STOCKS) do
    local m, h = market()[s.id], own().stock[s.id]
    local first = m.hist[math.max(1, #m.hist - 24)] or m.price
    add(p, {text = s.name, sub = string.format("$%.2f, a day %s", m.price, percent(m.price / first - 1)), right = h and money(h.count * m.price) or "", tone = m.price >= first and "good" or "bad", open = "stock:" .. s.id})
  end
  return p
end
end
