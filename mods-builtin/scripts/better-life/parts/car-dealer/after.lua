-- Car dealers, afterwards: the contract and what becomes of it.
--   a temporary plate   three days, five more when they do the papers for you. Whoever stops you takes it (Traffic stop hears "car_bought")
--   the warranty        20 days on a new car, 8 on a used one: what breaks is put right for nothing, unless a service was missed
--   a recall            some new cars have to come back once. It costs nothing; whoever does not care may have the fault on the road
--   a hidden fault      Rudy's cars. Ring him: he pays half, or laughs. What you have in writing counts at the small claims court ("claim")
-- Everything that happens to the car itself happens at Market's ("garage_do").

return function(vh, H)
  local A = {}
  local S, P, D = H.S, H.folk, H.deal
  local contracts, sold = H.contracts, H.sold
  local due                                      -- the day whose surprises are still to be drawn, once Market has answered
  local receipt                                  -- what the screen shows after the pen
  local nextGive = 0
  function A.find(ref) for i, c in ipairs(contracts) do if c.ref == ref then return c, i end end end
  function A.mine() local out = {} for i = #contracts, 1, -1 do if contracts[i].who == H.who() and not contracts[i].gone then out[#out + 1] = contracts[i] end end return out end
  function A.of(house) for _, c in ipairs(A.mine()) do if c.house == house.id then return c end end end
  function A.receipt() return receipt end
  function A.receiptRead() receipt = nil end

  -- ---------------------------------------------------------------- signed, paid, yours
  function A.conclude(id, deal, car)
    if A.find(deal.ref) then H.my().deals[id] = nil return H.save() end      -- told twice: one contract
    local h, my = P.BY[deal.house], H.my()
    local s = deal.sum or D.sum(h, deal, H.garage() and H.garage().terms)
    local c = D.contract(h, deal, car, S.day(), s)
    c.who = H.who()
    contracts[#contracts + 1] = c
    while #contracts > 24 do table.remove(contracts, 1) end
    sold[id], my.deals[id] = S.day(), nil
    local m = P.of(h)
    m.bought = m.bought + 1
    P.like(h, 1)                                  -- saves
    H.log("contract %s: %s, %d, warranty until %s", c.ref, c.model, c.price, tostring(c.till))
    local lines = {{text = "Price", right = H.money(c.price)}}
    if c.off then lines[#lines + 1] = {text = c.swap .. " in exchange", right = "- " .. H.money(c.off)} end
    if c.each then lines[#lines + 1] = {text = c.days .. " times", right = H.money(c.each)} end
    receipt = {title = "It is yours", text = c.name .. ". " .. (h.yard and (c.written and "He writes it on the back of an envelope." or "No receipt, no name.") or "The papers are in the app Documents. The temporary plate is good for " .. H.days(c.plate - S.day()) .. "."),
      lines = lines, total = s.now, on = A.receiptRead}
    if not h.yard then
      H.letter(h.who .. ", " .. h.place, "Your " .. c.name, "Thank you for your trust. " .. (H.floor.place(h) and "The car stands in front of our house, and the key is with you. " or "The car waits beside a road near you. The app Forecourt shows the way. ") .. "Where you park it, there it stays. " .. (c.each and (c.how == "lease" and "It is leased: " or "Still to pay: ") .. c.days .. " times " .. H.money(c.each) .. ". " or "") .. "The warranty runs for " .. H.days(c.till - S.day()) ..
        (c.till > S.day() and ", as long as no service is missed. " or ". ") .. "The temporary plate is good for " .. H.days(c.plate - S.day()) .. ": register the car before that.", "k:" .. c.ref)
      S.date("plate-" .. c.ref, "The temporary plate of the " .. c.name .. " runs out", c.plate, 10)
    end
    H.floor.bought(c.ref)
    A.docs()
    H.ask()
  end
  function A.look(g)                             -- Market has told which cars are yours
    local my = H.my()
    for _, row in ipairs(g.cars) do              -- an answer that was lost, by a load or a stop between the pen and the word: the car itself tells
      local c = row.ref and A.find(row.ref)
      if c and c.gone then c.gone = nil H.save() end
      if row.ref then for id, d in pairs(my.deals) do if d.ref == row.ref then A.conclude(id, d, row.id) break end end end
    end
    for _, d in pairs(my.deals) do if d.signed and not g.busy and (vh.ticks() - d.signed > 60000 or vh.ticks() < d.signed) then d.signed = nil H.save() end end      -- nothing came of it
    if due then local day = due due = nil A.surprises(day) end
  end
  vh.on("garage_gone", function(_, v)
    local c = type(v) == "table" and v.ref and A.find(v.ref)
    if not c then return end
    local _, i = A.find(v.ref)
    if v.why == "sold" or v.why == "swapped" then c.gone = S.day() else table.remove(contracts, i) end      -- an older save can bring it back
    S.undate("plate-" .. c.ref)
    if c.over then S.undate("lease-" .. c.ref) end
    if v.why == "undone" and c.who == H.who() then local m = P.of(P.BY[c.house]) m.bought = math.max(0, m.bought - 1) end      -- an older save: it was never bought
    if v.why == "missed" and c.who == H.who() then P.like(P.BY[c.house], -2) end
    H.save()
    A.docs()
  end)

  -- ---------------------------------------------------------------- days
  function A.newDay(day) due = day end
  function A.turn() due = S.day() A.docs() end
  function A.surprises(day)
    for _, c in ipairs(A.mine()) do
      local row, h = H.byRef(c.ref), P.BY[c.house]
      if row and c.seen ~= day then
        c.seen = day
        if day > c.day and day <= c.plate and not h.yard then vh.emit("car_bought", {from = H.ID, model = c.model, name = c.name, sum = c.price, t = S.minute(), trade = true}) end      -- the plate still counts; trade: Economy has heard of the car already
        if H.cfg.trouble then
          local r = c.recall
          if r and not r.told and day >= r.day then
            r.told = day
            H.letter(h.place, "Recall: " .. c.name, "Some cars of this series have a fault: " .. D.FAULTS[r.fault].text:sub(1, 1):lower() .. D.FAULTS[r.fault].text:sub(2) .. ", sooner or later. Yours may be one of them. We look at it and put it right, and it costs you nothing. Please do it within ten days.", "k:" .. c.ref)
            S.date("recall-" .. c.ref, "Recall of the " .. c.name, r.day + 10, 12)
          elseif r and r.told and not r.done and day > r.told + 10 then
            r.done = "late"
            if D.dice(c.ref, "recall")() < 0.6 then A.breaks(c, r.fault, "It is what the recall was about.") end
          else
            local id = D.trouble(c, row, day)
            if id then A.breaks(c, id) end
          end
        end
        if c.till == day then H.note(h.place, "The warranty of your " .. c.name .. " ends today") end
      end
    end
    H.save()
    A.docs()
  end
  function A.breaks(c, id, more)
    vh.emit("garage_do", {from = H.ID, car = c.car, act = "fault", fault = id})
    H.log("%s breaks: %s", c.model, id)
    H.letter("Your " .. c.name, "Something is wrong with it", D.FAULTS[id].text .. ". " .. (more and more .. " " or "") .. "Look at your contract in the app Showroom: there you see who pays for it.", "k:" .. c.ref)
    H.ask()
  end
  -- What of its faults the house puts right: {id, text, free = bool, why}
  function A.claims(c)
    local row, out = H.byRef(c.ref), {}
    if not row then return out end
    local ok, why = D.covered(c, row, S.day())
    for _, f in ipairs(row.faults) do
      local free = ok or c.first and true or false
      out[#out + 1] = {id = f.id, text = f.text, free = free, first = not ok and c.first or nil, why = not free and why or nil}
    end
    return out
  end
  function A.repair(c, id)                       -- answers why not
    if H.closed() then return H.closed() end
    for _, f in ipairs(A.claims(c)) do
      if f.id == id then
        if not f.free then return f.why end
        if f.first then c.first = nil end
        vh.emit("garage_do", {from = H.ID, car = c.car, act = "fix", fault = id})
        H.note(P.BY[c.house].who, "Somebody comes to the car with tools and puts it right. It costs you nothing.", "receipt")
        H.save()
        return H.ask()
      end
    end
    return "That is put right already"
  end
  function A.recall(c)
    if H.closed() then return H.closed() end
    local r = c.recall
    if not r or not r.told or r.done then return "There is nothing to do" end
    r.done = "yes"
    vh.emit("garage_do", {from = H.ID, car = c.car, act = "fix", fault = r.fault})
    S.undate("recall-" .. c.ref)
    P.like(P.BY[c.house], 1)
    H.note(P.BY[c.house].who, "Done. Thank you for coming, half of them never do.", "receipt")
  end

  -- ---------------------------------------------------------------- Rudy, and what he did not say
  vh.on("garage_lease_over", function(_, v)       -- the bank says it; the day to decide goes into the calendar
    local c = type(v) == "table" and v.ref and A.find(v.ref)
    if not c then return end
    c.over = math.floor(tonumber(v.till) or S.day() + 3)
    H.save()
    S.date("lease-" .. c.ref, "Keep the " .. c.name .. " or give it back", c.over, 18)
  end)
  vh.on("garage_found", function(_, v)
    local c = type(v) == "table" and v.ref and A.find(v.ref)
    if not c then return end
    c.found = c.found or {}
    c.found[#c.found + 1] = {id = tostring(v.fault), text = tostring(v.text), cost = math.max(20, math.floor(tonumber(v.cost) or 100))}
    H.save()
    H.letter("Your " .. c.name, "That is what he did not say", tostring(v.text) .. ". To put it right costs about " .. H.money(c.found[#c.found].cost) .. ". " .. P.BY[c.house].who .. " knew, or should have. Your contract is in the app Showroom.", "k:" .. c.ref)
    H.ask()
  end)
  function A.ring(c, f)                          -- he pays half, or he does not. Once for each fault
    if f.rang then return "You have rung him about that" end
    local h, d = P.BY[c.house], D.dice(c.ref, "ring", f.id)
    f.rang = true
    if d() < (c.written and 0.6 or 0.2) + P.of(h).like * 0.04 then
      f.paid = math.min(4000, D.round(f.cost / 2))
      A.give(f.paid, "Rudy pays half")
      H.note(h.who, "Fine, fine. Half of it, and you never tell anybody that I paid.")
    else
      P.like(h, -1)
      H.note(h.who, c.written and "What paper? I have never seen that paper." or "Sold as seen, my friend. Did I not say that?")
    end
    H.save()
  end
  function A.court(c, f)
    if f.court then return "The court has it already" end
    f.court = true
    vh.emit("claim", {from = H.ID, id = c.ref .. ":" .. f.id, who = P.BY[c.house].who, what = "A car with a fault that was kept from you: " .. f.text, sum = math.min(5000, f.cost - (f.paid or 0)), mine = true, proof = c.written and 2 or 0})
    P.like(P.BY[c.house], -3)
    H.save()
    H.note("Small claims", c.written and "With what he wrote down you have a good chance. It stands under Record and court." or "Your word against his. It stands under Record and court.")
  end

  -- ---------------------------------------------------------------- money for you, and papers
  function A.give(sum, what) local o = H.my().owed o[#o + 1] = {sum = sum, what = what} H.save() end
  function A.tick(now)
    local o = H.my().owed
    if #o == 0 or now < nextGive or H.closed() then return end
    nextGive = now + 15000
    local ok = vh.cash_add(o[1].sum)
    if not ok then return end
    vh.emit("income", {from = H.ID, what = o[1].what, sum = o[1].sum, kind = "dirty"})
    vh.note{kind = "receipt", title = "Car dealers", text = o[1].what, amount = "+ " .. H.money(o[1].sum)}
    table.remove(o, 1)
    H.save()
  end
  function A.docs()
    if not H.who() then return end
    local list, day = {}, S.day()
    for i, c in ipairs(A.mine()) do
      if i > 8 then break end
      if c.written then
        local h = P.BY[c.house]
        list[#list + 1] = {id = c.ref, group = "Cars", name = "Contract: " .. c.name, sub = h.place, app = H.ID .. ".showroom", path = "k:" .. c.ref, items = {{kind = "card", text = h.place, right = H.money(c.price), sub = c.name,
          fields = {{"Seller", h.who}, {"Paid by", c.how == "cash" and "one sum" or c.how == "loan" and "instalments" or "lease"}, {"In exchange", c.swap or "nothing"}, {"Warranty", c.till and (day <= c.till and H.days(c.till - day + 1) .. " left" or "run out") or "none"}, {"Temporary plate", day <= c.plate and "good for " .. H.days(c.plate - day + 1) or "run out"}}}}}
      end
    end
    vh.emit("docs", {from = H.ID, list = list})
  end
  vh.on("docs_ask", function() A.docs() end)
  vh.on("day_ask", function()
    for _, c in ipairs(A.mine()) do
      local r = c.recall
      if r and r.told and not r.done then return vh.emit("day_line", {from = "Car dealers", text = c.name .. " has to go back to the dealer, a recall"}) end
      if c.till == S.day() then return vh.emit("day_line", {from = "Car dealers", text = "the warranty of the " .. c.name .. " ends today"}) end
    end
  end)
  vh.on("date_ask", function()
    for _, c in ipairs(A.mine()) do
      local r = c.recall
      if S.day() <= c.plate and not P.BY[c.house].yard then S.date("plate-" .. c.ref, "The temporary plate of the " .. c.name .. " runs out", c.plate, 10) end
      if c.over and c.over >= S.day() then S.date("lease-" .. c.ref, "Keep the " .. c.name .. " or give it back", c.over, 18) end
      if r and r.told and not r.done then S.date("recall-" .. c.ref, "Recall of the " .. c.name, r.told + 10, 12) end
    end
  end)
  function A.line() local n = #A.mine() return n == 0 and "none yet" or n == 1 and "1 car" or n .. " cars" end
  return A
end
