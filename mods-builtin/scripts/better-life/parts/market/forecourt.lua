-- Market apps, the app Forecourt: new cars, used cars, your cars.
--   new        at once, or 20 % down and the rest in 5, 10 or 20 daily instalments. With Economy each instalment is a bill of its own
--              ("bill"); without it the app takes it itself, and after three missed ones the car is fetched back
--   used       eight a day, or those of the part Car trade while it answers ("car_offers"). What is wrong with one shows when you look it
--              over and when you drive it; every fault you know of brings the price down
--   your cars  the papers of each: where you left it, put right, sold, sent to the auction, reported stolen, recovered. Nobody brings one

return function(vh, H)
  local F = {}
  local S, C, Y, B, money, add = H.S, H.cars, H.yard, H.book, H.money, H.add
  local APP = "Forecourt"
  local DOWN, SOON = 0.2, 180                    -- the share paid at once; seconds until a new car is ready at the dealer's
  local BUDGETS = {{"Any price", 1e9}, {"Up to $10,000", 10000}, {"Up to $30,000", 30000}, {"Up to $75,000", 75000}, {"Up to $200,000", 200000}, {"What I can pay", 0}}
  local SORTS = {"Cheapest first", "Fastest first", "Dearest first"}
  local DAYS = {5, 10, 20}
  local find = {budget = 1, sort = 1, days = 2, paint = 1}
  local used = vh.store.get("used", {})          -- {day, list}
  if type(used) ~= "table" then used = {} end
  local trade, tradeAt, askedAt = nil, -1e9, -1e9      -- the offers of Car trade
  local shown                                    -- the offer whose car stands before you
  local rateDay, rateWho = tonumber(vh.store.get("rate_day", 0)) or 0, nil
  local LEASE = {down = 0.1, rest = 0.45, days = {[10] = true, [20] = true}, think = 3}      -- shares of the price; days to decide when it is over

  local function saveUsed() vh.store.set("used", used) end
  local function note(text, kind) H.note(APP, text, kind) end
  local function newCar(o)
    return {id = Y.newId(), model = o.model, name = o.name, state = o.state or 100, miles = o.miles or 0, faults = o.faults, paid = o.price, day = S.day(), ready = o.ready, paint = o.paint, pick = o.pick}
  end

  -- ---------------------------------------------------------------- instalments
  local function rate(days)                      -- what the bank takes on top, for ten days
    local e = H.economy()
    local s = e and tonumber(e.score) or 640
    return (s >= 740 and 0.04 or s >= 640 and 0.06 or 0.09) * days / 10
  end
  function F.noLoan(price)
    local e, c = H.economy(), 0
    if price < 3000 then return "Not under $3,000" end
    if e and e.broke then return "Not so soon after a bankruptcy" end
    if e and e.late then return "Not with late bills" end
    for _, car in ipairs(Y.cars) do if car.loan then c = c + 1 end end
    if c >= 2 then return "Two cars on instalments are the most" end
  end
  function F.plan(price, days)                   -- down, each day
    local down = math.ceil(price * DOWN)
    return down, math.ceil((price - down) * (1 + rate(days)) / days)
  end
  function F.lease(price, days)                  -- down, each day, and what it still costs to keep it at the end
    local down, rest = math.ceil(price * LEASE.down), math.ceil(price * LEASE.rest)
    return down, math.ceil(((price - down) * (1 + rate(days)) - rest) / days), rest
  end
  function F.terms()                             -- what the bank says today, for somebody else's desk (garage.lua)
    local loan, lease = {}, {}
    for _, d in ipairs(DAYS) do loan[#loan + 1] = {days = d, share = rate(d)} if LEASE.days[d] then lease[#lease + 1] = {days = d, share = rate(d)} end end
    return {down = DOWN, loan = loan, lease = lease, leaseDown = LEASE.down, leaseRest = LEASE.rest, least = 3000, no = F.noLoan(1e9)}
  end
  local function restOf(car) return (car.loan and car.loan.each * car.loan.n or 0) + (car.lease and car.lease.rest or 0) end
  F.restOf = restOf
  local function fetch(car, why, subject, text)     -- the car goes back to whoever it still belongs to
    Y.take(car)
    Y.remove(car, why)
    B.forgive(function(o) return o.kind == "rate" and o.id == car.id end)
    H.letter(APP, subject, text, "forecourt")
  end
  local function lastOne(car)                    -- the last instalment is paid
    car.loan = nil
    if car.lease then
      car.lease.over = S.day()
      vh.emit("garage_lease_over", {id = car.id, ref = car.ref, name = car.name, rest = car.lease.rest, till = S.day() + LEASE.think})
      return H.letter(APP, "Your lease is over", "The lease of your " .. car.name .. " is paid. Keep it for " .. money(car.lease.rest) .. ", or give it back. You have three days, then we fetch it.", "forecourt", "m:" .. car.id)
    end
    note(car.name .. " is paid off")
  end
  local function unpaid(car)                     -- three missed: the car goes
    car.loan.missed = (car.loan.missed or 0) + 1
    if car.loan.missed < 3 then
      Y.save()
      return H.letter(APP, "An instalment is missing", "We could not collect " .. money(car.loan.each) .. " for your " .. car.name .. ". We try again tomorrow. After three missed ones the car comes back to us.", "forecourt", "m:" .. car.id)
    end
    local inside = Y.inside()
    if inside and inside.car == car then car.loan.missed = 2; return end      -- not out of your hands: at the next try
    fetch(car, "missed", "Your car was fetched back", "Three instalments for your " .. car.name .. " were missing. It is ours again, and you owe us nothing more.")
    note(car.name .. " was fetched back: three instalments were missing", "alarm")
  end
  local function rates(day)                      -- one instalment for each car and day; days slept through are not made up for
    local who = H.who()
    if not who or day == rateDay and who == rateWho then return end
    if day == rateDay then for _, car in ipairs(Y.cars) do if car.loan and car.loan.last == nil and not car.who then car.loan.last = day end end end      -- a store from before 0.4
    rateDay, rateWho = day, who
    vh.store.set("rate_day", day)
    for i = #Y.cars, 1, -1 do
      local car = Y.cars[i]
      local l = car.loan
      if car.who and car.who ~= who then           -- the other one pays it, on a day you are them
      elseif car.lease and car.lease.over and day >= car.lease.over + LEASE.think then F.giveBack(car, true)
      elseif l and day ~= l.from and day ~= l.last and not l.asked then
        l.last = day
        if H.economy() then
          vh.emit("bill", {from = APP, what = "Instalment: " .. car.name, amount = l.each, kind = "instalment", t = S.minute()})
          l.n = l.n - 1
          if l.n <= 0 then lastOne(car) end
        else
          l.asked = true
          B.owe(l.each, {kind = "rate", id = car.id, text = "Instalment: " .. car.name, till = H.live() + 600})
        end
      end
    end
    Y.save()
  end
  B.DONE.rate = function(d)
    local car = Y.byId(d.id)
    if not car or not car.loan then return end
    car.loan.n, car.loan.asked, car.loan.missed = car.loan.n - 1, nil, 0
    vh.note{kind = "receipt", title = APP, text = d.text, amount = "- " .. money(d.sum)}
    if car.loan.n <= 0 then lastOne(car) end
    Y.save()
  end
  function F.wear(car)                           -- a leased one may come back used, not broken
    local under = 75 - (car.state or 100)
    return under > 0 and C.rounded(under / 100 * 0.25 * (car.paid or 20000)) or 0
  end
  function F.giveBack(car, late)                 -- the end of a lease. Answers why not
    if not car.lease or not car.lease.over then return "The lease runs on" end
    local inside = Y.inside()
    if inside and inside.car == car then return "Get out of it first" end      -- fetched on the next day
    local dents = car.wreck and F.wear({state = 5, paid = car.paid}) or F.wear(car)
    fetch(car, "over", "The lease is over", "We have your " .. car.name .. " back" .. (late and ", as nobody told us otherwise" or "") .. ". " .. (dents > 0 and "It was in a worse state than agreed: " .. money(dents) .. "." or "It was in good order. Thank you."))
    if dents > 0 then
      if H.economy() then vh.emit("bill", {from = APP, what = "Damage: " .. car.name, amount = dents, kind = "damage", t = S.minute()})
      else B.owe(dents, {kind = "back", id = car.id, text = "Damage: " .. car.name, till = H.live() + 1800}) end
    end
    note(car.name .. " is back with the dealer")
  end
  B.DONE.back = function(d, ok) if ok then vh.note{kind = "receipt", title = APP, text = d.text, amount = "- " .. money(d.sum)} end end
  B.FAIL.back = function(d)                      -- never paid: the small claims court has a word to say
    vh.emit("claim", {from = "market", id = "lease:" .. tostring(d.id), who = APP, what = d.text, sum = d.sum, mine = false, proof = 2})
  end
  B.FAIL.rate = function(d)
    local car = Y.byId(d.id)
    if car and car.loan then car.loan.asked = nil; unpaid(car) end
  end

  -- ---------------------------------------------------------------- buying
  B.DONE.car = function(d, ok)                   -- the car is part of the booking, so it is there after a load as well
    local swap = d.swap and Y.byId(d.swap)
    if not ok then
      if swap then swap.held = nil Y.save() end
      if d.ref then vh.emit("garage_state", {id = d.ref, state = "failed", why = "The bank did not book the payment"}) end
      return note(d.car.name .. " not bought: the bank did not book the payment", "error")
    end
    local car = Y.add(d.car)
    if not car then return end
    if swap then                                 -- part exchange: in the same moment, so that nobody ever has both or none
      B.forgive(function(o) return o.kind == "rate" and o.id == swap.id end)
      Y.remove(swap, "swapped")
    end
    if d.ref then H.garage.done(d, car) end
    vh.note{kind = "receipt", title = APP, text = car.name, amount = "- " .. money(d.sum)}
    if d.offer then
      for i, o in ipairs(used.list or {}) do if o.id == d.offer then table.remove(used.list, i); saveUsed(); break end end
      if d.trade then car.trade = d.trade vh.emit("car_facts_ask", {id = d.trade, from = "market"}); vh.emit("car_taken", {id = d.trade, from = "market"}); trade = nil end
      if shown and shown.id == d.offer and Y.viewing(shown) then Y.bought(car) end
      if shown and shown.id == d.offer then shown = nil end
    end
    Y.save()
    vh.emit("car_bought", {from = d.dealer or "market", model = car.model, name = car.name, sum = math.floor(d.price or d.sum), t = S.minute()})
    if d.ref then return end                     -- the dealer writes the letter
    local where = Y.lives(car) == "you" and "You sit in it already." or Y.stands(car) and "It stands where you looked at it, and the key is with you." or car.pick and car.pick.kind == "seller" and "It waits beside a road near you." or "It waits for you at a dealer's in three minutes."
    H.letter(APP, "Your " .. car.name, "Thank you. " .. money(d.price or d.sum) .. (car.loan and ", " .. money(d.sum) .. string.format(" of it paid, the rest in %d daily instalments of ", car.loan.n) .. money(car.loan.each) or ", paid in full")
      .. ". " .. where .. " From then on it stays where you park it. The app says where, under My cars.", "forecourt", "m:" .. car.id)
  end
  function F.buy(o, days)                        -- o: {model, name, price, ...}; answers why not
    local car = newCar(o)
    local sum = o.price
    if days then
      local no = F.noLoan(o.price)
      if no then return no end
      local down, each = F.plan(o.price, days)
      sum, car.loan = down, {each = each, n = days, from = S.day()}
    end
    local why = B.pay(sum, {kind = "car", text = "Car: " .. o.name, car = car, price = o.price, offer = o.id, trade = o.trade})
    if why then return why end
    if B.busy() then note(o.name .. ": the bank is booking your payment") end
  end
  local function known(list)                      -- faults somebody names, as far as we have a word for them
    local out = {}
    for _, id in ipairs(type(list) == "table" and list or {}) do if C.fault(id) then out[#out + 1] = id end end
    return out
  end
  F.known = known
  local function press(why) if why then note(why, "error") end end

  -- ---------------------------------------------------------------- used cars
  vh.on("car_offers", function(_, v)
    if type(v) ~= "table" or type(v.list) ~= "table" then return end
    local list = {}
    for i, t in ipairs(v.list) do
      if i > 12 then break end
      if type(t) == "table" and type(t.model) == "string" and tonumber(t.price) and (t.id ~= nil) then
        local r = C.get(t.model)
        list[#list + 1] = {id = "t" .. tostring(t.id), trade = t.id, model = t.model, name = tostring(t.name or r and r.name or t.model):sub(1, 40), price = math.max(1, math.floor(tonumber(t.price))),
          state = H.clamp(math.floor(tonumber(t.state) or 70), 5, 100), miles = math.max(0, math.floor(tonumber(t.miles) or 60000)), seller = tostring(t.seller or "The seller"):sub(1, 24), faults = known(t.faults), hints = {}, said = t.note and tostring(t.note):sub(1, 200)}
      end
    end
    if #list > 0 or trade then trade, tradeAt = list, vh.ticks() end      -- empty: the last one was sold
  end)
  vh.on("car_facts", function(_, v)              -- what is wrong with one of theirs: the same car has the same faults here
    if type(v) ~= "table" or v.id == nil then return end
    local list = known(v.faults)
    for _, o in ipairs(trade or {}) do if o.trade == v.id then o.faults = list end end
    if shown and shown.trade == v.id then shown.faults = list end
    for _, c in ipairs(Y.cars) do
      if c.trade == v.id then c.trade = nil if not (c.faults and c.faults[1]) and list[1] then c.faults = list end Y.save() end
    end
  end)
  local function offers()
    if vh.ticks() - askedAt > 30000 then askedAt = vh.ticks(); vh.emit("car_wanted", {}) end
    if shown and shown.trade then return trade and vh.ticks() - tradeAt < 90000 and trade or {shown} end
    return trade and vh.ticks() - tradeAt < 90000 and trade or used.list or {}
  end
  local function offer(id) if shown and shown.id == id then return shown end for _, o in ipairs(offers()) do if o.id == id then return o end end for _, o in ipairs(used.list or {}) do if o.id == id then return o end end end
  local function priceOf(o)                      -- what you know of brings it down, and what you bargained
    local p = o.price
    for id in pairs(o.known or {}) do local f = C.fault(id); if f then p = p * (1 - f.off) end end
    p = p * (1 - (o.less or 0))
    local step = p >= 1000 and 50 or 5
    return math.max(5, math.floor(p / step + 0.5) * step)
  end
  F.priceOf, F.offer = priceOf, offer
  local function learn(o, drive)                 -- what shows now: standing, or on the road
    o.known = o.known or {}
    local new = {}
    for _, id in ipairs(o.faults) do
      local f = C.fault(id)
      if f and (f.drive == true) == drive and not o.known[id] then o.known[id] = true; new[#new + 1] = f.text end
    end
    if drive then o.driven = true else o.looked = true end
    saveUsed()
    note(#new > 0 and table.concat(new, ". ") .. ". That brings the price down." or drive and "It drives as it should" or "Nothing wrong to be seen")
  end
  local function haggle(o)                       -- twice; the third time the seller has had enough
    o.asked = (o.asked or 0) + 1
    local most = o.floor and H.clamp(1 - o.floor / o.price, 0, 0.2) or 0.06
    if o.why and H.faces.pressed(o) then most = most + 0.03 end      -- told you that the money is needed
    if o.asked > 2 then
      if Y.viewing(o) then Y.endView("off") end
      o.gone = true
      saveUsed()
      return note(o.seller .. " has had enough and sells to somebody else", "alarm")
    end
    o.less = o.asked == 1 and most / 2 or most
    saveUsed()
    note(o.seller .. ": " .. (o.asked == 1 and "All right, " or "My last word: ") .. money(priceOf(o)))
  end
  local function buyUsed(o)
    if o.gone then return "Too late, it is sold" end
    return F.buy({model = o.model, name = o.name, price = priceOf(o), state = o.state, miles = o.miles, faults = o.faults, id = o.id, trade = o.trade, pick = {kind = "seller"}})
  end
  local talk
  function talk(o)
    local why = B.why(priceOf(o))
    vh.talk{name = o.seller, ped = Y.out() and Y.out().seller and Y.out().seller.ped or nil, text = o.driven and "And? Is it yours?" or "Look at it as long as you like. Drive it, if you want.", seconds = 60,
      options = {{id = "buy", text = "I buy it", right = money(priceOf(o)), why = why}, {id = "less", text = "That is too much"}, {id = "drive", text = "Let me drive it", why = o.driven and "You have driven it" or nil}, {id = "why", text = "Why do you sell it?", why = o.why and "You have asked that" or nil}, {id = "no", text = "It is not for me"}},
      on_answer = function(id)
        if not Y.viewing(o) then return end
        if id == "buy" then press(buyUsed(o)) elseif id == "less" then haggle(o)
        elseif id == "why" then
          o.why = true
          saveUsed()
          note(o.seller .. ": " .. H.faces.reason(o))
          vh.after(300, function() if Y.viewing(o) then talk(o) end end)
        elseif id == "drive" then Y.testDrive() elseif id == "no" then Y.endView("off") end
      end}
  end
  local function view(o)
    if o.gone then return "Too late, it is sold" end
    local why = Y.view(o, o.seller, {looked = function() learn(o, false) end, driven = function() learn(o, true) end, talk = function() talk(o) end, over = function(how)
      if shown == o then shown = nil end
      if how == "kept" then
        o.gone = true
        saveUsed()
        note(o.seller .. " has reported the car as stolen", "alarm")
      elseif how == "left" then note(o.seller .. " has driven home. The offer stands until tomorrow.") end
    end})
    if not why then
      shown = o
      if o.trade then vh.emit("car_facts_ask", {id = o.trade, from = "market"}) end
    end
    return why
  end

  -- ---------------------------------------------------------------- your cars
  B.DONE.fix = function(d, ok)
    local car = Y.byId(d.id)
    if not car then return end
    if not ok then return note("Not put right: the bank did not book the payment", "error") end
    local left = {}                              -- nobody can put right what nobody knows of
    for _, id in ipairs(car.faults or {}) do if car.hidden and car.hidden[id] then left[#left + 1] = id end end
    local wreck = car.wreck
    if d.claim then vh.emit("car_claim", {from = "market", fault = "own", sum = math.max(0, C.repair(car) - d.sum)}) end      -- the insurer pays the rest
    car.state, car.faults, car.wreck, car.claim = 100, left[1] and left or nil, nil, nil
    if wreck then Y.move(car, H.lost.pick("repair", car.at), 120) else Y.renew(car) end      -- a wreck is taken to a workshop; else somebody comes with tools
    car.spent = (car.spent or 0) + d.sum
    Y.passOn(car, "fixed", wreck and 0.5 or nil)
    Y.save()
    vh.note{kind = "receipt", title = APP, text = wreck and car.name .. " is in the workshop" or car.name .. " is put right where it stands", amount = "- " .. money(d.sum)}
  end
  local function fix(car)
    local inside = Y.inside()
    local why = B.why(C.repair(car)) or car.stolen and H.lost.missing(car) or inside and inside.car == car and "Get out of it first" or nil
    if why then return why end
    return B.pay(C.repair(car), {kind = "fix", id = car.id, text = "Workshop: " .. car.name})
  end
  function F.dealer(car) return math.max(0, C.dealer(car) - restOf(car)) end
  local function sell(car)
    local why = car.lease and "It belongs to the dealer until you buy it" or car.held and "It is part of a deal" or H.closed() or B.busy() and "One moment, the bank is busy" or Y.take(car)
    if why then return why end
    local sum = F.dealer(car)
    B.forgive(function(o) return o.kind == "rate" and o.id == car.id end)
    Y.remove(car)
    B.give(sum, {app = APP, text = car.name .. " sold", kind = "sale", sold = {kind = "sold", data = {car = car}, key = "car-" .. tostring(car.id)}})
  end
  -- The enforcement office takes a car for a debt (Economy, "seize_ask"): the cheapest that covers it, else the dearest. Not one that is
  -- financed, at the auction, a wreck, or stands beside you.
  vh.on("seize_ask", function(_, v)
    local sum = type(v) == "table" and v.id and tonumber(v.sum)
    if not sum or sum < 1 then return end
    local best
    for _, c in ipairs(Y.cars) do
      local worth = F.dealer(c)
      if worth > 0 and not c.loan and not c.lease and not c.held and not c.lot and not c.wreck and not c.stolen and not Y.near(c) then
        local old = best and F.dealer(best)
        if not old or old < sum and worth > old or worth >= sum and worth < old then best = c end
      end
    end
    if not best then return end
    local worth = F.dealer(best)
    Y.remove(best, "seized")
    H.log("%s seized for a debt of %d", best.model, sum // 1)
    vh.emit("seized", {id = v.id, name = best.name, sum = worth})
  end)
  B.DONE.payoff = function(d, ok)
    local car = Y.byId(d.id)
    if not ok or not car then return note("The bank did not book the payment", "error") end
    B.forgive(function(o) return o.kind == "rate" and o.id == car.id end)
    car.loan, car.lease = nil, nil
    Y.save()
    note(car.name .. " is paid off")
  end

  -- ---------------------------------------------------------------- the app
  local function bankRow(p) if B.busy() then add(p, {kind = "text", tone = "warn", text = "The bank is booking your payment."}) end end
  local function most() local k = BUDGETS[find.budget]; return k[2] > 0 and k[2] or math.max(vh.cash() or 0, (vh.has("bank") and vh.bank() or 0) - 1) end
  local function sorted(list)
    local out, top = {}, most()
    for _, r in ipairs(list) do if r.price <= top then out[#out + 1] = r end end
    table.sort(out, function(a, b)
      if find.sort == 2 and a.mph ~= b.mph then return a.mph > b.mph end
      if a.price ~= b.price then if find.sort == 3 then return a.price > b.price end return a.price < b.price end
      return a.name < b.name
    end)
    return out
  end
  local function turn(key, count) return function(by) find[key] = (find[key] - 1 + (by == 0 and 1 or by)) % count + 1 end end
  local function stateRow(o) return C.stateText(o.state) .. " · " .. H.miles(o.miles or 0) end

  local function pageNew()
    local p = {title = "New cars", {kind = "step", text = "Budget", right = BUDGETS[find.budget][1], on = turn("budget", #BUDGETS)}, {kind = "step", text = "Order", right = SORTS[find.sort], on = turn("sort", #SORTS)}}
    for _, k in ipairs(C.classes) do
      local list = sorted(k.cars)
      if #list > 0 then
        local low = math.huge
        for _, r in ipairs(list) do low = math.min(low, r.price) end
        add(p, {text = k.name, sub = "from " .. money(low), right = tostring(#list), open = "c:" .. k.id})
      end
    end
    if #p == 2 then add(p, {kind = "text", text = "Nothing for that much money."}) end
    return p
  end
  local function pageClass(k)
    local p = {title = k.name}
    for _, r in ipairs(sorted(k.cars)) do add(p, {text = r.name, sub = "about " .. H.speed(r.mph), right = money(r.price), open = "n:" .. r.model}) end
    if #p == 0 then add(p, {kind = "text", text = "Nothing for that much money."}) end
    return p
  end
  local function pageModel(r)
    local days = DAYS[find.days]
    local down, each = F.plan(r.price, days)
    local p = {title = r.name, {kind = "card", picture = r.model, text = r.class.name, right = "new", sub = r.name, fields = {{"Price", money(r.price)}, {"Top speed", "about " .. H.speed(r.mph)}, {"Ready in", H.time(SOON)}, {"Worth next day", money(C.value({model = r.model}))}}}}
    local function buy(d)
      local paint
      if H.cfg.paint and find.paint == 2 then
        local mine = S.car(S.me())
        paint = mine and Y.paintOf(mine)
        if not paint or #paint == 0 then return note("Sit in the car whose paint you want", "error") end
      end
      press(F.buy({model = r.model, name = r.name, price = r.price, ready = H.live() + SOON, paint = paint, pick = H.lost.pick("dealer")}, d))
    end
    if H.cfg.paint then add(p, {kind = "step", text = "Paint", right = find.paint == 2 and "Like the car I sit in" or "As it comes", on = turn("paint", 2)}) end
    local unknown = not S.model(r.model) and "This game does not know that car" or nil
    add(p, {kind = "button", text = "Buy for " .. money(r.price), why = unknown or B.why(r.price), confirm = "Buy " .. r.name .. " for " .. money(r.price) .. "?", on = function() buy() end})
    add(p, {kind = "section", text = "Instalments"})
    add(p, {kind = "step", text = "How long", right = days .. " days", on = turn("days", #DAYS)})
    add(p, {kind = "button", text = money(down) .. " now, " .. money(each) .. " a day", why = unknown or F.noLoan(r.price) or B.why(down), confirm = "Pay " .. money(down) .. " now and " .. money(each) .. string.format(" on each of %d days?", days), on = function() buy(days) end})
    add(p, {kind = "text", tone = "quiet", text = "All in all " .. money(down + each * days) .. ". Above $5,000 the money comes from your account."})
    return p
  end
  local function pageUsed()
    local p, c = {title = "Used cars"}, 0
    for _, o in ipairs(offers()) do
      if not o.gone then c = c + 1; add(p, {text = o.name, sub = stateRow(o), right = money(priceOf(o)), open = "u:" .. o.id}) end
    end
    add(p, {kind = "text", tone = "quiet", text = c == 0 and "Nothing today. New offers come with the next day." or "The offers stand until the end of the day."})
    return p
  end
  local function pageOffer(o)
    if not o or o.gone then return {title = "Used cars", {kind = "text", text = "That car is sold."}} end
    local r, price = C.get(o.model), priceOf(o)
    local p = {title = o.name, {kind = "card", picture = o.model, text = o.seller, right = C.stateText(o.state), sub = o.name, fields = {{"Price", money(price)}, {"Driven", H.miles(o.miles)}, {"New it costs", r and money(r.price) or "not known"}, {"Condition", math.floor(o.state) .. " %"}}}}
    if o.said then add(p, {kind = "text", text = o.said}) end
    if o.why then add(p, {kind = "text", text = o.seller .. ": " .. H.faces.reason(o)}) end
    if #o.hints > 0 and not o.looked then
      add(p, {kind = "section", text = "The seller says"})
      for _, id in ipairs(o.hints) do local f = C.fault(id); if f then add(p, {kind = "text", text = f.hint .. "."}) end end
    end
    if o.known and next(o.known) then
      add(p, {kind = "section", text = "You found"})
      for _, f in ipairs(C.FAULTS) do if o.known[f.id] then add(p, {text = f.text, tone = "warn", right = "- " .. math.floor(f.off * 100) .. " %"}) end end
    end
    local here = Y.viewing(o)
    if here then
      add(p, {kind = "button", text = "Drive it for three minutes", why = o.driven and "You have driven it" or Y.out().test and "You are driving it" or nil, on = function() Y.testDrive() end})
    else add(p, {kind = "button", text = "Have it shown to me", on = function() press(view(o)) end}) end
    add(p, {text = "Bargain", sub = "Twice. Then " .. o.seller .. " has had enough.", on = function() haggle(o) end, why = (o.asked or 0) >= 2 and "That was the last word" or nil})
    add(p, {kind = "button", text = "Buy for " .. money(price), why = not S.model(o.model) and "This game does not know that car" or B.why(price),
      confirm = (o.looked and o.driven) and "Buy " .. o.name .. " for " .. money(price) .. "?" or "Buy it without having looked and driven? What is wrong with it is yours as well.", on = function() press(buyUsed(o)) end})
    if here then add(p, {kind = "button", text = "It is not for me", danger = true, on = function() Y.endView("off") end}) end
    return p
  end
  local function pageMine()
    local p = {title = "My cars"}
    for _, c in ipairs(Y.cars) do
      local how, at = Y.lives(c)
      local where = c.lot and "at the auction" or c.held and "part of a deal" or how == "coming" and "in " .. H.time(c.ready - H.live()) or how == "pickup" and "to be fetched" or how == "parked" and S.area(at) or how == "you" and "you sit in it" or how == "none" and "a moment" or how == "wreck" and "a wreck" or how
      add(p, {text = c.name, sub = stateRow(c), right = where, tone = c.wreck and "bad" or nil, picture = Y.picture(c), open = "m:" .. c.id})
    end
    if #p == 0 then add(p, {kind = "text", text = "You have no car yet."}) end
    return p
  end
  local function pageCar(c)
    if not c then return {title = "My cars", {kind = "text", text = "That car is not yours any more."}} end
    local repair, left, how, at = C.repair(c), restOf(c), Y.lives(c)
    local p = {title = c.name, {kind = "card", picture = Y.picture(c) or c.model, text = "Yours since day " .. (c.day and math.max(1, S.day() - c.day + 1) or 1), right = c.wreck and "wreck" or C.stateText(c.state), tone = c.wreck and "bad" or nil, sub = c.name,
      fields = {{"Worth", money(C.worth(c))}, {"Paid", money(c.paid or 0)}, {"Driven", H.miles(c.miles or 0)}, {"Condition", math.floor(c.state) .. " %"}, {how == "pickup" and "Waits in" or "Last parked", at and S.area(at) or "no place"}, {"Still to pay", money(left)}}}}
    p[1].text = "Your car"
    local where = Y.where(c)
    add(p, {kind = "text", tone = (how == "stolen" or how == "wreck" or c.sunk) and "warn" or nil, text = where:sub(1, 1):upper() .. where:sub(2) .. "."})
    if c.pick then add(p, {kind = "button", text = "Show me the way", sub = "To the place where it waits", why = how == "none" and "Its place comes in a moment" or nil, on = function() press(H.lost.guide(c)) end}) end
    if how == "stolen" then
      add(p, {kind = "button", text = "Report it stolen", why = c.stolen.told and "The police look for it already" or H.closed(), sub = H.lost.insured(c) and "Not found in three days: the insurance pays " .. money(H.lost.pays(c)) or "It is not insured. The police look for it longer", on = function() press(H.lost.report(c)) end})
      return p
    end
    if c.claim and c.wreck then
      add(p, {kind = "section", text = "The insurance"})
      local own, sum = H.lost.excess(c), H.lost.pays(c)
      add(p, {text = "Put it right", sub = "Your share. The insurance pays the rest", right = money(own), why = B.why(own), confirm = "Pay " .. money(own) .. " for " .. c.name .. "?", on = function() press(H.lost.claim(c, "repair")) end})
      add(p, {text = "Pay it out", sub = left > 0 and "Less what is still open for it" or "Nine tenths of what it was worth", right = money(sum), danger = true, confirm = "Give up " .. c.name .. " for " .. money(sum) .. "?", on = function() press(H.lost.claim(c, "payout")) end})
    end
    if repair > 0 then
      for _, id in ipairs(c.faults or {}) do local f = not (c.hidden and c.hidden[id]) and C.fault(id); if f then add(p, {text = f.text, tone = "warn"}) end end
      add(p, {text = "Have it put right", sub = c.wreck and "They fetch it. It waits for you at the workshop" or "Somebody comes to it with tools", right = money(repair), why = c.lot and "It stands at the auction house" or B.why(repair), confirm = "Have " .. c.name .. " put right for " .. money(repair) .. "?", on = function() press(fix(c)) end})
    end
    if c.loan then
      add(p, {kind = "section", text = "Instalments"})
      add(p, {text = c.loan.n .. " to go", sub = (c.loan.missed or 0) > 0 and c.loan.missed .. " missed" or "one each day of the game", right = money(c.loan.each)})
      if c.lease then add(p, {kind = "text", tone = "quiet", text = "Leased. At the end you keep it for " .. money(c.lease.rest) .. " or give it back."}) end
      add(p, {text = c.lease and "Buy it now" or "Pay the rest at once", right = money(left), why = B.why(left), confirm = "Pay " .. money(left) .. " now?", on = function() press(B.pay(left, {kind = "payoff", id = c.id, text = "Car paid off: " .. c.name})) end})
    end
    if c.lease and c.lease.over then
      add(p, {kind = "section", text = "The lease is over"})
      add(p, {kind = "button", text = "Keep it for " .. money(c.lease.rest), why = B.why(c.lease.rest), confirm = "Buy " .. c.name .. " for " .. money(c.lease.rest) .. "?", on = function() press(B.pay(c.lease.rest, {kind = "payoff", id = c.id, text = "Car paid off: " .. c.name})) end})
      add(p, {text = "Give it back", sub = F.wear(c) > 0 and "It is in a worse state than agreed" or "In good order", right = F.wear(c) > 0 and money(F.wear(c)) or "free", danger = true, confirm = "Give " .. c.name .. " back?", on = function() press(F.giveBack(c)) end})
    end
    if how == "parked" then
      add(p, {kind = "section", text = "You cannot get to it"})
      add(p, {text = "Have it recovered", sub = "Out of the water, a wall or the ground, to a workshop", right = money(H.lost.towFee(c)), why = H.lost.towWhy(c), confirm = "Have " .. c.name .. " brought to a workshop for " .. money(H.lost.towFee(c)) .. "?", on = function() press(H.lost.tow(c)) end})
    end
    if c.lease then return p end                 -- nobody sells what is not theirs
    add(p, {kind = "section", text = "Selling"})
    local _, past = C.history(c.life)
    if past then add(p, {kind = "text", tone = "quiet", text = "What it went through counts: " .. past .. "."}) end
    add(p, {text = "To a dealer", sub = "At once, for less than it is worth and never more than it cost you", right = money(F.dealer(c)), why = c.hot and "It has no papers. Sit in it, and the app Gavel takes it as parts" or c.lot and "It stands at the auction house" or H.closed(), confirm = "Sell " .. c.name .. " for " .. money(F.dealer(c)) .. "?", danger = true, on = function() press(sell(c)) end})
    add(p, {text = "At the auction", sub = "With the app Gavel", why = c.hot and "It has no papers. Sit in it, and the app Gavel takes it as parts" or c.lot and "It stands at the auction house" or c.held and "It is part of a deal" or c.loan and "Pay it off first" or nil, on = function() press(H.gavel.offer(c)) end})
    return p
  end
  local function start()
    local p = {title = APP, {kind = "head", text = "My cars", right = tostring(#Y.cars), sub = Y.line()}}
    bankRow(p)
    add(p, {text = "New cars", sub = #C.list .. " of all kinds", open = "new"})
    add(p, {text = "Used cars", sub = "Look, drive, bargain", right = tostring(#offers()), open = "used"})
    add(p, {text = "My cars", right = tostring(#Y.cars), open = "mine"})
    add(p, {kind = "text", tone = "quiet", text = "A new car waits for you at a dealer's after three minutes. A used one you see before you buy. Yours stay where you park them."})
    return p
  end
  if vh.has("phone_app") then
    vh.phone_app{id = "forecourt", name = APP, icon = "car", colour = 0x2E6F9E, view = function(path)
      local kind, rest = path:match("^(%w):(.+)$")
      local p
      if path == "new" then p = pageNew() elseif path == "used" then p = pageUsed() elseif path == "mine" then p = pageMine()
      elseif kind == "c" and C.class(rest) then p = pageClass(C.class(rest)) elseif kind == "n" and C.get(rest) then p = pageModel(C.get(rest))
      elseif kind == "u" then p = pageOffer(offer(rest)) elseif kind == "m" then p = pageCar(Y.byId(math.tointeger(tonumber(rest))))
      else return start() end
      if B.busy() then table.insert(p, 1, {kind = "text", tone = "warn", text = "The bank is booking your payment."}) end
      return p
    end}
  end

  function F.day(day)
    if used.day ~= day and not (shown and not shown.trade) then used = {day = day, list = C.offers(day)}; saveUsed() end
    rates(day)
  end
  function F.tick()                              -- one that waits for you is ready: said once
    for _, c in ipairs(Y.cars) do
      if c.ready and c.ready <= H.live() and (c.at or c.pick and c.pick.x or not c.pick) then
        c.ready = nil
        Y.save()
        local at = c.at or c.pick
        if c.pick then note(c.name .. " is ready: " .. (c.pick.name or "beside the road") .. ", " .. S.area(at) .. ". Fetch it whenever you like.") end
      end
    end
  end
  function F.turn() if used.day and H.who() ~= rateWho then rates(S.day()) end end      -- you are somebody else now: their instalments of today
  function F.line() return #Y.cars == 0 and "none yet" or #Y.cars == 1 and "1 car" or #Y.cars .. " cars" end
  return F
end
