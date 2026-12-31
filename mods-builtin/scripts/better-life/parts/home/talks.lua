-- Talking about the price: the seller and their reason, haggling, a deposit, somebody else who wants the same home, part exchange.
-- Part of parts/home (estate.lua loads it and shares the table A). VINCO (PolyForm Noncommercial 1.0.0), own work.
--   seller    drawn once for a home and kept: why they sell, and the least they take (85 to 97 % of the price). No dice after that: a
--             true reason of yours lowers it, a number out of thin air does not. Three offers a day, then they have heard enough
--   price     what you agreed on holds until midnight of the next day. A deposit of 2 % holds it for three days, keeps others away and
--             counts when you buy. If you do not buy, the seller keeps it. Now and then it is the seller who backs out (trust.lua)
--   others    now and then somebody else wants a home you marked or haggled for. Their limit is set at that moment and never changes
--   exchange  a home of yours in part payment: 92 % of its worth less the mortgage on it, in one booking
return function(vh, A)
  local H, S, R = A.H, A.S, {}
  local seller = vh.store.get("seller", {})       -- home id -> {why, floor, since, deal, till, cash, held, day, n, said}
  local away = vh.store.get("away", {})           -- home id -> the day it is for sale again
  local rival = vh.store.get("rival", nil)        -- {id, name, limit, bid, till}
  local WHY = {{"The seller has found work in another state.", 0.92}, {"The seller is getting a divorce and wants it over with.", 0.87}, {"The seller inherited it and is in no hurry.", 0.97},
    {"The seller has bought something larger.", 0.93}, {"The seller needs the money, and soon.", 0.85}}
  local HOLD, SWAP = 0.02, 0.92
  R.HOLD, R.SWAP = HOLD, SWAP
  local function keep() A.save("seller", seller) end
  function R.of(h)
    local s = seller[h.id]
    if type(s) ~= "table" then
      local w = math.random(#WHY)
      s = {why = w, floor = WHY[w][2] + math.random(0, 20) / 1000, since = S.day() - math.random(0, 12)}
      seller[h.id] = s
      keep()
    end
    return s
  end
  function R.why(h) return WHY[R.of(h).why][1] end
  local function holds(s) return s and s.deal and s.till and S.day() <= s.till end
  function R.gone(h) return h.id ~= nil and away[h.id] ~= nil and S.day() < away[h.id] end
  local function forced(h) local l = A.hammer and A.hammer.lot() return l ~= nil and l.id == h.id and l.state ~= "over" end      -- the court sells it
  function R.back(h)                              -- somebody else gets it by no fault of yours, or you by another way: the deposit comes back
    local s = seller[h.id]
    local sum = s and math.floor(tonumber(s.held) or 0) or 0
    if sum < 1 then return end
    s.held = nil
    keep()
    A.owe(sum, "Deposit back: " .. A.short(h))
  end
  function R.leave(h, days)                       -- somebody else has it for a while
    R.back(h)
    away[h.id], seller[h.id] = S.day() + days, nil
    if rival and rival.id == h.id then rival = nil; vh.store.delete("rival") end
    A.save("away", away)
    keep()
    S.undate("deal-" .. h.id)
  end
  function R.rival(h) return rival and rival.id == h.id and rival or nil end
  function R.agreed(h)                            -- nil: as listed
    local s = h.id and seller[h.id]
    if not holds(s) then return R.rival(h or {}) and h.id and math.max(A.listed(h), rival.bid) or nil end
    return rival and rival.id == h.id and not s.held and math.max(s.deal, rival.bid) or s.deal
  end
  function R.held(h) local s = seller[h.id]; return holds(s) and tonumber(s.held) or 0 end
  function R.state(h) local s = seller[h.id]; return holds(s) and s or nil end
  function R.cashOnly(h) local s = seller[h.id]; return holds(s) and s.cash == true end

  -- ---------------------------------------------------------------- an offer
  function R.reasons(h)                           -- the ones that are true today: {id, what you say, how much they let go}
    local list, s = {{id = "cash", text = "I pay in full, at once", cut = 0.02}}, R.of(h)
    local sum = A.looks and A.looks.sum(h) or 0
    if sum > 0 then list[#list + 1] = {id = "faults", text = "The repairs cost " .. A.money(sum), cut = math.min(0.12, sum / A.listed(h))} end
    if S.day() - s.since >= 8 then list[#list + 1] = {id = "long", text = "It has been for sale for a long time", cut = 0.03} end
    if A.town and A.town.trend(h.area) < -0.005 then list[#list + 1] = {id = "market", text = "Prices are falling here", cut = 0.02} end
    list[#list + 1] = {id = "none", text = "It is all I want to pay", cut = 0}
    return list
  end
  local function least(h, cut)
    local i = A.looks and A.looks.agent(h)
    return R.of(h).floor - cut - (i and A.looks.trust(i) >= 70 and 0.01 or 0) - (i == 2 and 0.01 or 0)
  end
  function R.hint(h, i)                           -- what the agent thinks, by how well you know each other
    local s = R.of(h)
    if i == 1 or A.looks.trust(i) >= 65 then return "Between us: they would take " .. A.money(A.rounded(A.listed(h) * s.floor)) .. ", with a good reason less." end
    return s.floor <= 0.89 and "I would try. They want it over with." or s.floor >= 0.95 and "Not much less. There is no hurry." or "A little less, if you tell them why."
  end
  local function agree(h, price, cash, till)
    local s = R.of(h)
    s.deal, s.till, s.cash = price, till or S.day() + 1, cash or nil
    keep()
    S.date("deal-" .. h.id, "Price ends: " .. A.short(h), s.till, 22, h)
  end
  R.agree = agree
  function R.left(h) local s = R.of(h); return s.day == S.day() and math.max(0, 3 - (s.n or 0)) or 3 end
  function R.offer(h, percent, id)                -- -> "yes", "counter" and the price, "no", "later"
    local s = R.of(h)
    if R.left(h) == 0 then return "later" end
    if s.day ~= S.day() then s.day, s.n = S.day(), 0 end
    s.n = s.n + 1
    local cut = 0
    for _, r in ipairs(R.reasons(h)) do if r.id == id then cut = r.cut end end
    local list, ratio, low = A.listed(h), 1 - percent / 100, least(h, cut)
    s.counter = nil
    if ratio >= low - 0.0001 then
      local price = A.rounded(list * ratio)
      agree(h, price, id == "cash")
      s.said = "Agreed"
      keep()
      return "yes", price
    end
    if ratio >= low - 0.05 then
      s.counter, s.cashy = A.rounded(list * math.max(low, (1 + ratio) / 2)), id == "cash" or nil
      s.said = "They want " .. A.money(s.counter)
      keep()
      return "counter", s.counter
    end
    s.said = s.n >= 3 and "They have heard enough for today" or "No. That is too little"
    keep()
    return "no"
  end
  function R.take(h)                              -- the seller's own number
    local s = R.of(h)
    if not s.counter then return end
    local price, cash = s.counter, s.cashy
    s.counter, s.cashy, s.said = nil, nil, "Agreed"
    agree(h, price, cash)
    A.say(A.short(h) .. " - agreed, " .. A.money(price) .. " until tomorrow night")
  end
  local function tell(h, how, price)
    A.say(A.short(h) .. (how == "yes" and " - agreed, " .. A.money(price) .. " until tomorrow night" or how == "counter" and " - they want " .. A.money(price) or how == "later" and " - the seller has heard enough for today" or " - no, that is too little"))
  end
  R.tell = tell
  R.CUTS = {3, 6, 10, 15}
  function R.best(h) local b; for _, r in ipairs(R.reasons(h)) do if r.id ~= "cash" and (not b or r.cut > b.cut) then b = r end end return b end
  function R.panel(h)                             -- at the door, with your best reason
    local options, best = {}, R.best(h)
    for i, c in ipairs(R.CUTS) do options[i] = {id = tostring(c), text = c .. " % less", right = A.money(A.rounded(A.listed(h) * (1 - c / 100)))} end
    local s = R.of(h)
    if s.counter then options[#options + 1] = {id = "take", text = "Take what they want", right = A.money(s.counter)} end
    local facts = {{"Price", A.money(A.listed(h))}, {"You say", best.text}, {"Offers left today", R.left(h)}}
    if s.counter then facts[#facts + 1] = {"They want", A.money(s.counter), tone = "good"} end
    if s.said and s.day == S.day() then facts[#facts + 1] = {"What they said last", s.said} end
    H.W.decide{title = "Your offer", window = {icon = "home", look = "counter", sub = A.short(h), right = R.left(h) .. " of 3", facts = facts, says = false}, text = A.short(h) .. ", " .. A.money(A.listed(h)) .. ". You say: " .. best.text .. ".", note = "Three offers a day.", options = options, confirm = "Offer it", cancel = "Not now",
      on_answer = function(id)
        if id == "take" then return R.take(h) end
        if not id then return end
        local how, price = R.offer(h, tonumber(id), best.id)
        tell(h, how, price)
        if how == "counter" and R.left(h) > 0 then vh.after(300, function() R.panel(h) end) end
      end}
  end

  -- ---------------------------------------------------------------- a deposit
  function R.deposit(h) return math.max(50, math.floor(A.price(h) * HOLD * (A.trust and A.trust.factor() or 1))) end      -- dearer after a conviction (trust.lua)
  function R.whyNot(h)
    local s = R.state(h)
    if s and s.held then return "It is reserved already" end
    if forced(h) then return "The court sells it, nobody can reserve it" end
    return A.busy() or R.rival(h) and "First settle it with the other buyer" or A.have() < R.deposit(h) and "Not enough money" or nil
  end
  function R.hold(h)
    local no = R.whyNot(h)
    if no then return A.say(no) end
    local why = A.pay(R.deposit(h), {kind = "hold", k = h.id, price = A.price(h), text = "Reserved: " .. A.short(h)})
    if why then return A.say("not reserved - " .. why) end
  end
  function A.DONE.hold(d, ok)
    local h = A.byId(d.k)
    if not h or H.owned()[h.id] or R.gone(h) or forced(h) then return "back" end
    if not ok then return A.say("not reserved - the bank did not book the payment") end
    local s = R.of(h)
    if s.held then return "back" end
    s.held = d.sum
    agree(h, d.price, s.cash, S.day() + 3)
    vh.note{kind = "receipt", title = A.short(h), text = "Reserved for three days. The deposit counts when you buy", amount = "- " .. A.money(d.sum)}
  end

  -- ---------------------------------------------------------------- somebody else
  local NAMES = {"Greta Holm", "Andre Pike", "Lucia Ferro", "Tom Sayles", "Nadia Brandt", "Victor Amaya"}
  function R.wants(h, limit)                      -- LIMIT and the first bid are set here and stay
    rival = {id = h.id, name = NAMES[math.random(#NAMES)], limit = A.rounded(A.listed(h) * limit), till = S.day() + 1}
    rival.bid = math.min(rival.limit, A.rounded(A.listed(h) * 0.95))
    A.save("rival", rival)
    A.letter("somebody else wants it", A.short(h) .. ": " .. rival.name .. " offers " .. A.money(rival.bid) .. ". Without an answer it is sold at noon tomorrow.", "o:" .. h.id)
    A.say(A.short(h) .. " - " .. rival.name .. " wants it too, until noon tomorrow")
  end
  function R.next(percent) return math.max(rival.bid + 50, A.rounded(rival.bid * (1 + percent / 100))) end
  function R.bid(h, sum)                          -- yours; true: the home is promised to you
    if not R.rival(h) or sum <= rival.bid then return false end
    local name = rival.name
    if sum > rival.limit then
      rival = nil
      vh.store.delete("rival")
      agree(h, sum, nil, S.day() + 1)
      A.say(name .. " gives up. " .. A.short(h) .. " is promised to you for " .. A.money(sum) .. " until tomorrow night")
      return true
    end
    rival.bid = math.min(rival.limit, math.max(sum + 50, A.rounded(sum * 1.02)))
    if rival.bid <= sum then rival.bid = sum + 50; rival.limit = math.max(rival.limit, rival.bid) end
    A.save("rival", rival)
    A.say(name .. " offers more: " .. A.money(rival.bid))
    return false
  end

  -- ---------------------------------------------------------------- a home of yours in part payment
  function R.credit(o) return math.floor(A.value(o) * SWAP) - A.left(H.keyOf(o)) end
  function R.whyNoSwap(h, o)
    if A.busy() then return A.busy() end
    if H.lastSafe(o) then return "Empty the safe first" end
    if A.toDo(o) then return "Not before the work on it is done" end
    local rest = A.price(h) - R.held(h) - R.credit(o)
    if R.credit(o) < 1 then return "The mortgage is higher than that" end
    if rest < 1 then return "It has to be a dearer home" end
    return A.have() < rest and "Not enough money" or nil
  end
  function R.swap(h, o)
    local why = R.whyNoSwap(h, o)
    if why then return A.say(why) end
    local rest = A.price(h) - R.held(h) - R.credit(o)
    why = A.pay(rest, {kind = "swap", k = h.id, old = H.keyOf(o), price = A.price(h), offer = math.floor(A.value(o) * SWAP), credit = R.credit(o), bank = A.left(H.keyOf(o)), text = "Part exchange: " .. A.short(h)})
    if why then return A.say("no exchange - " .. why) end
    if A.busy() then A.say(A.short(h) .. " - the money is on its way") end
  end
  function A.DONE.swap(d, ok)
    local h, o = A.byId(d.k), A.byKey(d.old)
    if not h or not o or H.owned()[h.id] then return "back" end
    if not ok then return A.say("no exchange - the bank did not book the payment") end
    if A.sales then A.sales.done(o, {sum = d.credit, offer = d.offer, bank = d.bank, fee = 0}) end
    H.lose(o)
    return A.DONE.buy({kind = "buy", k = d.k, price = d.price, sum = d.sum, text = d.text}, true)
  end

  -- ---------------------------------------------------------------- every day at noon, and what ends it
  function R.again()
    local day = S.day()
    for id, back in pairs(away) do away[id] = math.min(back, day + 5) end
    for _, s in pairs(seller) do
      s.since = math.min(s.since or day, day)
      if s.till then s.till = math.min(s.till, day + 3) end
    end
    if rival then rival.till = math.min(rival.till, day + 1); A.save("rival", rival) end
    A.save("away", away)
    keep()
  end
  function R.bought(h)
    seller[h.id] = nil
    if R.rival(h) then rival = nil; vh.store.delete("rival") end
    keep()
    S.undate("deal-" .. h.id)
  end
  function R.noon()
    local day = S.day()
    for id, back in pairs(away) do if day >= back then away[id] = nil end end
    A.save("away", away)
    for id, s in pairs(seller) do
      local h = A.byId(id)
      if not h then seller[id] = nil
      elseif s.deal and day > (s.till or 0) then
        if s.held then
          A.letter("your reservation has ended", A.short(h) .. ": the three days are over. The seller keeps the deposit of " .. A.money(s.held) .. ".", "h:" .. id)
          A.say(A.short(h) .. " - the reservation has ended, the deposit is gone")
        end
        s.deal, s.till, s.held, s.cash = nil, nil, nil, nil
        S.undate("deal-" .. id)
      elseif s.held and A.trust and H.cfg().rivals ~= false and s.till - day <= 1 and math.random(100) <= 6 then
        A.trust.backsOut(h, s)
        away[id] = day + 5
        A.save("away", away)
      elseif s.held and day == s.till then
        A.letter("your reservation ends tonight", A.short(h) .. ": buy it today, or the seller keeps " .. A.money(s.held) .. ".", "h:" .. id)
      end
    end
    keep()
    if rival then
      local h = A.byId(rival.id)
      if not h or H.owned()[rival.id] or H.cfg().rivals == false then rival = nil; vh.store.delete("rival")
      elseif day >= rival.till then
        local name = rival.name
        R.leave(h, 4)
        A.letter("it is sold", A.short(h) .. " went to " .. name .. ". Sometimes the bank says no to them, and it comes back in a few days.")
        A.say(A.short(h) .. " - sold to " .. name)
      end
    elseif H.cfg().rivals ~= false then
      local list = {}
      for _, h in ipairs(H.list) do
        local s = seller[h.id]
        local seen = A.looks and A.looks.seen(h)
        if not H.owned()[h.id] and not R.gone(h) and not (s and s.held) and (A.fav[h.id] or holds(s) or seen and day - (seen.on or 0) <= 3) then list[#list + 1] = h end
      end
      if #list > 0 and math.random(100) <= 12 then R.wants(list[math.random(#list)], 0.93 + math.random() * 0.14) end
    end
  end
  return R
end
